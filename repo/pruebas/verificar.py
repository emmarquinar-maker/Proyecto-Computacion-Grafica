"""Pruebas locales de los componentes de ruta, choque, GLB y órdenes."""
import csv, importlib.util, json, os, platform, struct, subprocess, tempfile
from pathlib import Path
R=Path(__file__).resolve().parents[1]
O=Path(os.environ.get('POOL_RESULTADOS',R/'resultados')).resolve()
O.mkdir(parents=True,exist_ok=True)
src=(R/'src/main.cpp').read_text()
core=src[src.index('bool rayTriangle('):src.index('bool pickFloor(')]
core+=src[src.index('class PoolRoutes'):src.index('int main(int argc')]
shim=r'''
#include <algorithm>
#include <cmath>
#include <vector>
#include <string>
#include <cassert>
#include <iostream>
#include <array>
#include <fstream>
#include <filesystem>
#include <limits>
#include <queue>
#include <chrono>
#include <stdexcept>
namespace fs=std::filesystem;
struct vec2 {float x,y; vec2(float a,float b):x(a),y(b){}};
struct vec3 {float x,y,z; vec3(float p=0):x(p),y(p),z(p){} vec3(float a,float b,float c):x(a),y(b),z(c){}};
vec3 operator+(vec3 a,vec3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
vec3 operator-(vec3 a,vec3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
vec3 operator*(vec3 a,float b){return {a.x*b,a.y*b,a.z*b};}
vec3 operator/(vec3 a,float b){return a*(1/b);}
vec3& operator+=(vec3& a,vec3 b){return a=a+b;}
namespace glm {
float dot(vec3 a,vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
vec3 cross(vec3 a,vec3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
vec3 min(vec3 a,vec3 b){return {std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)};}
vec3 max(vec3 a,vec3 b){return {std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)};}
float length(vec2 v){return std::hypot(v.x,v.y);}
float length(vec3 v){return std::sqrt(dot(v,v));}}
struct Triangle {vec3 a,b,c;};
struct Model {};
'''
probe=r'''
int main(){
 PoolRoutes routes("rutas_pool.txt");
 const std::array<vec3,6> p{{{-5.8f,0,1.2f},{6,0,1.2f},{18.6f,0,1.2f},
 {-20.3f,.005f,-1.3f},{-10.1f,-.0758f,8},{9.4f,-.132f,-29.4f}}};
 std::cout<<"origen,destino,puntos,longitud_m,latencia_ms\n";
 for(int i=0;i<6;++i) for(int j=0;j<6;++j) if(i!=j){
   auto a=std::chrono::steady_clock::now();
   auto path=routes.route(p[i],p[j]);
   auto b=std::chrono::steady_clock::now();
   assert(!path.empty() && glm::length(path.front()-p[i])==0 && glm::length(path.back()-p[j])==0);
   float total=0;
   for(std::size_t k=1;k<path.size();++k) total+=glm::length(path[k]-path[k-1]);
   std::cout<<i+1<<','<<j+1<<','<<path.size()<<','<<total<<','<<std::chrono::duration<double,std::milli>(b-a).count()<<'\n';
 }
 assert(routes.route({6,4,1.2f},p[0]).empty());
 Walls w({{{1,0,-2},{1,2,-2},{1,2,2}},{{1,0,-2},{1,2,2},{1,0,2}}});
 Avatar avatar{"Enzo",1.72f};
 avatar.place({0,0,0}); avatar.route.push_back({2,0,0}); avatar.moving=true;
 assert(avatar.move(3,w));
 assert(avatar.position.x>.70f && avatar.position.x<.75f && !avatar.moving);
 const float x=avatar.position.x;
 avatar.route.push_back({x,0,1}); avatar.moving=true;
 assert(!avatar.move(3,w)&&avatar.position.z==1.f);
 std::cerr<<"Choque, parada, movimiento paralelo y rechazo de otro piso: aprobados\n";
}
'''
with tempfile.TemporaryDirectory() as folder:
    p=Path(folder)
    (p/'prueba.cpp').write_text(shim+core+probe)
    subprocess.run(['g++','-std=c++17','-O2',str(p/'prueba.cpp'),'-o',str(p/'prueba')],check=True)
    test=subprocess.run([str(p/'prueba')],cwd=R,check=True,text=True,capture_output=True)
    (O/'rutas.csv').write_text(test.stdout)
    (O/'pruebas_cpp.txt').write_text(test.stderr+platform.platform()+'\n'+subprocess.check_output(['g++','--version'],text=True).splitlines()[0]+'\n')
spec=importlib.util.spec_from_file_location('voz',R/'voz.py')
voice=importlib.util.module_from_spec(spec)
spec.loader.exec_module(voice)
people=('Enzo','Renzo','Fabrizio','Akemi','Gustavo','Frank')
destinations={'aula A uno':'A1','aula A2':'A2','aula A tres':'A3','aula be dos':'B2','vereda posterior':'VEREDA','parque':'PARQUE'}
text=[(f'{name}, ve a {label}',f'{name} {code}') for name in people for label,code in destinations.items()]
text+= [(f'{name}, detente',f'{name} DETENER') for name in people]
text += [(x,None) for x in ('Alguien, ve al parque','Enzo y Frank, ve al parque','Enzo, ve al aula C cuatro','', 'Frank, ve al parque o a la vereda','Akemi, parque')]
with (O/'ordenes_texto.csv').open('w',newline='') as f:
    w=csv.writer(f)
    w.writerow(('entrada','esperada','obtenida','acierto'))
    for phrase,expected in text:
        got=voice.classify(phrase)
        w.writerow((phrase,expected,got,int(got==expected)))
models=[]
for path in sorted((R/'assets/avatars').glob('*.glb')):
    with path.open('rb') as f:
        header=f.read(20)
        data=json.loads(f.read(struct.unpack_from('<I',header,12)[0]))
    actions=[a['name'] for a in data.get('animations',[])]
    joints=max(len(s['joints']) for s in data.get('skins',[]))
    morphs=sum(len(p.get('targets',[])) for m in data['meshes'] for p in m['primitives'])
    assert joints==51 and any('ciclo en sitio' in a for a in actions)
    models.append(dict(archivo=path.name,huesos=joints,acciones=actions,morphs=morphs))
assert len(models)==6
(O/'glb.json').write_text(json.dumps(models,ensure_ascii=False,indent=2))
