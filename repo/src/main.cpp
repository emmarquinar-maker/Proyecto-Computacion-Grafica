#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include <GL/glext.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#include <memory>
#include <iterator>
#include <assimp/Importer.hpp>
#include <assimp/config.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/quaternion.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>
#include <queue>
#include <functional>

namespace fs = std::filesystem;
using glm::vec2;
using glm::vec3;
using glm::mat4;

const char* vertexSource = R"(
#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
layout(location=3) in ivec4 joints;
layout(location=4) in vec4 weights;
layout(location=5) in vec4 vertexColor;
uniform mat4 bones[56];
uniform mat4 meshTransform;
uniform bool skinned;
uniform mat4 model, view, projection;
out vec3 worldNormal;
out vec2 texcoord;
out vec3 tint;
void main(){
    mat4 local = meshTransform;
    if (skinned && dot(weights,vec4(1)) > 0.0)
        local = bones[joints.x]*weights.x + bones[joints.y]*weights.y
              + bones[joints.z]*weights.z + bones[joints.w]*weights.w;
    mat4 world = model * local;
    worldNormal = mat3(transpose(inverse(world))) * normal;
    texcoord = uv;
    tint = vertexColor.rgb;
    gl_Position = projection * view * world * vec4(position, 1);
})";
const char* fragmentSource = R"(
#version 330 core
in vec3 worldNormal;
in vec2 texcoord;
in vec3 tint;
uniform vec3 color;
uniform bool textured;
uniform sampler2D albedo;
out vec4 pixel;
void main(){
    vec3 sampled = textured ? pow(texture(albedo, texcoord).rgb, vec3(2.2)) : vec3(1);
    vec3 base = color * tint * sampled;
    float light = 0.64 + 0.36 * max(dot(normalize(worldNormal),normalize(vec3(.4,.8,.5))),0);
    pixel = vec4(pow(clamp(base * light, 0.0, 1.0), vec3(1.0/2.2)), 1);
})";

GLuint shader(GLenum type, const char* source) {
    GLuint id = glCreateShader(type);
    glShaderSource(id, 1, &source, nullptr);
    glCompileShader(id);
    GLint ok = 0;
    glGetShaderiv(id, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048]{};
        glGetShaderInfoLog(id, sizeof(log), nullptr, log);
        throw std::runtime_error(log);
    }
    return id;
}

GLuint program() {
    GLuint p = glCreateProgram();
    GLuint v = shader(GL_VERTEX_SHADER, vertexSource);
    GLuint f = shader(GL_FRAGMENT_SHADER, fragmentSource);
    glAttachShader(p,v);
    glAttachShader(p,f);
    glLinkProgram(p);
    glDeleteShader(v);
    glDeleteShader(f);
    GLint ok = 0;
    glGetProgramiv(p,GL_LINK_STATUS,&ok);
    if (!ok) throw std::runtime_error("No se pudieron enlazar los shaders.");
    return p;
}

constexpr unsigned maxBones=56;
struct Vertex {
    vec3 position, normal;
    vec2 uv;
    glm::ivec4 joints{0};
    glm::vec4 weights{0};
    glm::vec4 tint{1};
};
struct Bone { const aiNode* node; mat4 offset; };
mat4 matrix(const aiMatrix4x4& m) {
    return glm::transpose(mat4(m.a1,m.a2,m.a3,m.a4,m.b1,m.b2,m.b3,m.b4,
                               m.c1,m.c2,m.c3,m.c4,m.d1,m.d2,m.d3,m.d4));
}
using NodeTransforms=std::unordered_map<const aiNode*,mat4>;
using Channels=std::unordered_map<std::string,const aiNodeAnim*>;

template<class Key,class Value,class Convert,class Mix>
Value sample(const Key* keys,unsigned count,double time,Value fallback,Convert convert,Mix mix) {
    if (!count) return fallback;
    if (count==1 || time<=keys[0].mTime) return convert(keys[0].mValue);
    if (time>=keys[count-1].mTime) return convert(keys[count-1].mValue);
    const Key* upper=std::upper_bound(keys,keys+count,time,[](double t,const Key& key){
        return t<key.mTime;
    });
    const Key* lower=upper-1;
    const float weight=static_cast<float>((time-lower->mTime)/(upper->mTime-lower->mTime));
    return mix(convert(lower->mValue),convert(upper->mValue),weight);
}
vec3 vector(const aiVector3D& v) { return {v.x,v.y,v.z}; }
glm::quat quaternion(const aiQuaternion& q) { return {q.w,q.x,q.y,q.z}; }
void evaluate(const aiNode& node,const mat4& parent,const Channels& channels,double time,NodeTransforms& result) {
    mat4 local=matrix(node.mTransformation);
    const auto channel=channels.find(node.mName.C_Str());
    if (channel!=channels.end()) {
        const auto& c=*channel->second;
        aiVector3D scale,translation;
        aiQuaternion rotation;
        node.mTransformation.Decompose(scale,rotation,translation);
        const auto lerp=[](vec3 a,vec3 b,float w){return glm::mix(a,b,w);};
        const auto slerp=[](glm::quat a,glm::quat b,float w){return glm::normalize(glm::slerp(a,b,w));};
        const auto pos=sample(c.mPositionKeys,c.mNumPositionKeys,time,vector(translation),vector,lerp);
        const auto rot=sample(c.mRotationKeys,c.mNumRotationKeys,time,quaternion(rotation),quaternion,slerp);
        const auto scl=sample(c.mScalingKeys,c.mNumScalingKeys,time,vector(scale),vector,lerp);
        local=glm::translate(mat4(1),pos)*glm::mat4_cast(rot)*glm::scale(mat4(1),scl);
    }
    const mat4 global=parent*local;
    result.emplace(&node,global);
    for (unsigned i=0;i<node.mNumChildren;++i) evaluate(*node.mChildren[i],global,channels,time,result);
}
void meshOwners(const aiNode& node,std::vector<const aiNode*>& owners) {
    for (unsigned i=0;i<node.mNumMeshes;++i) owners.at(node.mMeshes[i])=&node;
    for (unsigned i=0;i<node.mNumChildren;++i) meshOwners(*node.mChildren[i],owners);
}
struct Triangle { vec3 a,b,c; };
struct Batch {
    GLuint vao=0;
    GLsizei count=0;
    GLuint texture=0;
    vec3 color{.72f};
    const aiNode* owner=nullptr;
    std::vector<Bone> bones;
};
struct Model {
    std::unique_ptr<Assimp::Importer> importer;
    const aiScene* scene=nullptr;
    const aiAnimation* walk=nullptr;
    Channels walkChannels;
    NodeTransforms rest;
    std::vector<Batch> batches;
    std::vector<Triangle> triangles;
    vec3 minimum{std::numeric_limits<float>::max()};
    vec3 maximum{-std::numeric_limits<float>::max()};
};

GLuint pixels(unsigned w,unsigned h,const void* rgba) {
    GLuint id=0;
    glGenTextures(1,&id);
    glBindTexture(GL_TEXTURE_2D,id);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    return id;
}

GLuint loadTexture(const aiScene& scene, const fs::path& folder, const aiString& reference) {
    const aiTexture* embedded=scene.GetEmbeddedTexture(reference.C_Str());
    if (embedded && embedded->mHeight) {
        std::vector<unsigned char> rgba;
        for (std::size_t i=0;i<std::size_t(embedded->mWidth)*embedded->mHeight;++i) {
            const auto& p=embedded->pcData[i];
            rgba.insert(rgba.end(),{p.r,p.g,p.b,p.a});
        }
        return pixels(embedded->mWidth,embedded->mHeight,rgba.data());
    }
    std::vector<unsigned char> file;
    const unsigned char* bytes = nullptr;
    std::size_t size = 0;
    if (embedded) {
        bytes = reinterpret_cast<const unsigned char*>(embedded->pcData);
        size = embedded->mWidth;
    } else {
        std::string relative=reference.C_Str();
        std::replace(relative.begin(),relative.end(),char(92),'/');
        std::ifstream input(folder/fs::path(relative),std::ios::binary);
        if (!input) throw std::runtime_error("No se encontró la imagen.");
        file.assign(std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>());
        bytes=file.data();
        size=file.size();
    }
    if (!size || size>static_cast<std::size_t>(std::numeric_limits<int>::max()))
        throw std::runtime_error("Tamaño de imagen inválido.");
    int w=0,h=0;
    std::unique_ptr<unsigned char,decltype(&stbi_image_free)> image(
        stbi_load_from_memory(bytes,static_cast<int>(size),&w,&h,nullptr,4),stbi_image_free);
    if (!image) throw std::runtime_error("No se pudo decodificar la imagen.");
    return pixels(static_cast<unsigned>(w),static_cast<unsigned>(h),image.get());
}

Model loadModel(const fs::path& path,bool keepTriangles) {
    Model model;
    model.importer=std::make_unique<Assimp::Importer>();
    const bool animated=path.filename().string().find("_Final.glb")!=std::string::npos;
    model.importer->SetPropertyInteger(AI_CONFIG_PP_LBW_MAX_WEIGHTS,4);
    unsigned flags=aiProcess_Triangulate | aiProcess_GenSmoothNormals | aiProcess_LimitBoneWeights | aiProcess_FlipUVs;
    if (!animated) flags|=aiProcess_PreTransformVertices;
    const aiScene* scene=model.importer->ReadFile(path.string(),flags);
    if (!scene || !scene->HasMeshes())
        throw std::runtime_error(path.string()+": "+model.importer->GetErrorString());
    model.scene=scene;
    std::vector<const aiNode*> owners(scene->mNumMeshes,scene->mRootNode);
    if (animated) {
        meshOwners(*scene->mRootNode,owners);
        evaluate(*scene->mRootNode,mat4(1),{},0,model.rest);
        for (unsigned i=0;i<scene->mNumAnimations;++i) {
            const auto* clip=scene->mAnimations[i];
            if (std::string(clip->mName.C_Str()).find("ciclo en sitio")!=std::string::npos) {
                model.walk=clip;
                for (unsigned j=0;j<clip->mNumChannels;++j)
                    model.walkChannels.emplace(clip->mChannels[j]->mNodeName.C_Str(),clip->mChannels[j]);
                break;
            }
        }
        if (!model.walk) throw std::runtime_error("Falta la caminata en sitio: "+path.string());
    }
    std::unordered_map<std::string,GLuint> textures;
    for (unsigned i=0;i<scene->mNumMeshes;++i) {
        const aiMesh& mesh=*scene->mMeshes[i];
        Batch batch;
        batch.owner=animated?owners[i]:nullptr;
        const mat4 restMesh=animated?model.rest.at(batch.owner):mat4(1);
        std::vector<Vertex> vertices;
        std::vector<unsigned> indices;
        for (unsigned j=0;j<mesh.mNumVertices;++j) {
            const auto p=mesh.mVertices[j];
            const auto n=mesh.mNormals[j];
            const auto uv=mesh.HasTextureCoords(0)?mesh.mTextureCoords[0][j]:aiVector3D{};
            Vertex vertex{{p.x,p.y,p.z},{n.x,n.y,n.z},{uv.x,uv.y}};
            if (mesh.HasVertexColors(0)) {
                const auto rgba=mesh.mColors[0][j];
                vertex.tint={rgba.r,rgba.g,rgba.b,rgba.a};
            }
            const vec3 world=vec3(restMesh*glm::vec4(vertex.position,1));
            model.minimum=glm::min(model.minimum,world);
            model.maximum=glm::max(model.maximum,world);
            vertices.push_back(vertex);
        }
        for (unsigned j=0;j<mesh.mNumFaces;++j) {
            const aiFace& face=mesh.mFaces[j];
            if (face.mNumIndices!=3) continue;
            const unsigned* f=face.mIndices;
            indices.insert(indices.end(),f,f+3);
            if (keepTriangles)
                model.triangles.push_back({vertices[f[0]].position,vertices[f[1]].position,vertices[f[2]].position});
        }
        if (indices.empty()) continue;
        const aiMaterial* material=scene->mMaterials[mesh.mMaterialIndex];
        if (mesh.mNumBones>maxBones) throw std::runtime_error("Demasiados huesos en una malla.");
        for (unsigned b=0;b<mesh.mNumBones;++b) {
            const auto& bone=*mesh.mBones[b];
            const auto* node=scene->mRootNode->FindNode(bone.mName);
            if (!node) throw std::runtime_error("El esqueleto tiene un hueso sin nodo.");
            batch.bones.push_back({node,matrix(bone.mOffsetMatrix)});
            for (unsigned w=0;w<bone.mNumWeights;++w) {
                const auto& weight=bone.mWeights[w];
                auto& v=vertices.at(weight.mVertexId);
                for (int slot=0;slot<4;++slot) {
                    if (v.weights[slot]!=0) continue;
                    v.joints[slot]=static_cast<int>(b);
                    v.weights[slot]=weight.mWeight;
                    break;
                }
            }
        }
        for (auto& v:vertices) {
            const float sum=glm::dot(v.weights,glm::vec4(1));
            if (sum>0) v.weights/=sum;
        }
        aiColor4D color;
        if (aiGetMaterialColor(material,AI_MATKEY_BASE_COLOR,&color)==AI_SUCCESS ||
            aiGetMaterialColor(material,AI_MATKEY_COLOR_DIFFUSE,&color)==AI_SUCCESS)
            batch.color={color.r,color.g,color.b};
        aiString ref;
        if (material->GetTexture(aiTextureType_BASE_COLOR,0,&ref)==AI_SUCCESS ||
            material->GetTexture(aiTextureType_DIFFUSE,0,&ref)==AI_SUCCESS) {
            auto [entry,inserted]=textures.try_emplace(ref.C_Str(),0);
            if (inserted) {
                try { entry->second=loadTexture(*scene,path.parent_path(),ref); }
                catch (const std::exception& e) {
                    std::cerr << path << " / " << ref.C_Str() << ": " << e.what() << '\n';
                }
            }
            batch.texture=entry->second;
        }
        GLuint vbo=0,ebo=0;
        glGenVertexArrays(1,&batch.vao);
        glGenBuffers(1,&vbo);
        glGenBuffers(1,&ebo);
        glBindVertexArray(batch.vao);
        glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,indices.size()*sizeof(unsigned),indices.data(),GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,position)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,normal)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,uv)));
        glEnableVertexAttribArray(3);
        glVertexAttribIPointer(3,4,GL_INT,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,joints)));
        glEnableVertexAttribArray(4);
        glVertexAttribPointer(4,4,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,weights)));
        glEnableVertexAttribArray(5);
        glVertexAttribPointer(5,4,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,tint)));
        glBindVertexArray(0);
        batch.count=static_cast<GLsizei>(indices.size());
        model.batches.push_back(batch);
    }
    if (model.batches.empty()) throw std::runtime_error("Modelo sin triángulos: "+path.string());
    return model;
}

void draw(const Model& model,GLuint p,const mat4& transform,float walkTime=0,bool moving=false) {
    NodeTransforms animated;
    if (moving && model.walk) {
        const double speed=model.walk->mTicksPerSecond>0?model.walk->mTicksPerSecond:1;
        const double duration=model.walk->mDuration;
        const double time=duration>0?std::fmod(walkTime*speed,duration):0;
        evaluate(*model.scene->mRootNode,mat4(1),model.walkChannels,time,animated);
    }
    const auto& pose=animated.empty()?model.rest:animated;
    glUniformMatrix4fv(glGetUniformLocation(p,"model"),1,GL_FALSE,glm::value_ptr(transform));
    for (const auto& batch:model.batches) {
        const mat4 local=batch.owner?pose.at(batch.owner):mat4(1);
        glUniformMatrix4fv(glGetUniformLocation(p,"meshTransform"),1,GL_FALSE,glm::value_ptr(local));
        glUniform1i(glGetUniformLocation(p,"skinned"),!batch.bones.empty());
        if (!batch.bones.empty()) {
            std::array<mat4,maxBones> transforms;
            for (std::size_t i=0;i<batch.bones.size();++i) {
                const auto& bone=batch.bones[i];
                transforms[i]=pose.at(bone.node)*bone.offset;
            }
            glUniformMatrix4fv(glGetUniformLocation(p,"bones[0]"),static_cast<GLsizei>(batch.bones.size()),
                               GL_FALSE,glm::value_ptr(transforms[0]));
        }
        glUniform3fv(glGetUniformLocation(p,"color"),1,glm::value_ptr(batch.color));
        glUniform1i(glGetUniformLocation(p,"textured"),batch.texture!=0);
        glBindTexture(GL_TEXTURE_2D,batch.texture);
        glBindVertexArray(batch.vao);
        glDrawElements(GL_TRIANGLES,batch.count,GL_UNSIGNED_INT,nullptr);
    }
}

// Double-sided ray intersection, also used for selecting a floor with the mouse.
bool rayTriangle(const Triangle& t,vec3 origin,vec3 direction,float& distance) {
    const vec3 ab=t.b-t.a, ac=t.c-t.a;
    const vec3 p=glm::cross(direction,ac);
    const float det=glm::dot(ab,p);
    if (std::abs(det)<1e-7f) return false;
    const vec3 d=origin-t.a;
    const float u=glm::dot(d,p)/det;
    if (u<0 || u>1) return false;
    const vec3 q=glm::cross(d,ab);
    const float v=glm::dot(direction,q)/det;
    if (v<0 || u+v>1) return false;
    distance=glm::dot(ac,q)/det;
    return distance>0;
}

class Walls {
    struct Surface { Triangle triangle; vec3 low,high; };
    std::vector<Surface> surfaces;
public:
    explicit Walls(const std::vector<Triangle>& triangles) {
        for (const Triangle& t:triangles) {
            const vec3 normal=glm::cross(t.b-t.a,t.c-t.a);
            const float area=glm::length(normal);
            if (area<1e-7f || std::abs(normal.y)/area>.65f) continue;
            surfaces.push_back({t,glm::min(t.a,glm::min(t.b,t.c)),glm::max(t.a,glm::max(t.b,t.c))});
        }
    }

    float allowedFraction(vec3 from,vec3 to,float height) const {
        constexpr float radius=.26f, gap=.018f;
        const vec3 step=to-from;
        const float horizontal=glm::length(vec2(step.x,step.z));
        if (horizontal<1e-5f) return 1.f;
        const vec3 direction=step/horizontal;
        const vec3 side{-direction.z,0,direction.x};
        const vec3 low=glm::min(from,to)-vec3(radius+gap,0,radius+gap);
        const vec3 high=glm::max(from,to)+vec3(radius+gap,height,radius+gap);
        float safe=horizontal;
        for (const auto& wall:surfaces) {
            if (wall.high.x<low.x || wall.low.x>high.x ||
                wall.high.y<low.y || wall.low.y>high.y ||
                wall.high.z<low.z || wall.low.z>high.z) continue;
            for (const float offset:{-.24f,-.12f,0.f,.12f,.24f}) {
                const float lead=std::sqrt(radius*radius-offset*offset);
                for (const float level:{.20f,.52f,.82f}) {
                    const vec3 origin=from+side*offset+vec3(0,height*level,0);
                    float distance=0;
                    if (rayTriangle(wall.triangle,origin,direction,distance))
                        safe=std::min(safe,distance-lead-gap);
                }
            }
            if (safe<=0) return 0.f;
        }
        return std::clamp(safe/horizontal,0.f,1.f);
    }
};

struct Avatar {
    std::string name;
    float height;
    Model model;
    std::vector<vec3> route;
    vec3 position{0};
    std::size_t next=1;
    float heading=0;
    float walkTime=0;
    bool moving=false;
    std::string voiceDestination;

    void place(vec3 point) {
        voiceDestination.clear();
        route={point};
        position=point;
        next=1;
        moving=false;
    }
    bool move(float dt,const Walls& walls) {
        if (moving) walkTime+=dt;
        float budget=1.2f*dt;
        while (moving && next<route.size() && budget>0) {
            const vec3 diff=route[next]-position;
            const float distance=glm::length(diff);
            if (glm::length(vec2(diff.x,diff.z))>0.001f) heading=std::atan2(diff.x,diff.z);
            const vec3 target=distance<=budget?route[next]:position+diff*(budget/distance);
            const float allowed=walls.allowedFraction(position,target,height);
            if (allowed<1.f) {
                place(position+(target-position)*allowed);
                return true;
            }
            if (distance<=budget) {
                position=route[next++];
                budget-=distance;
            } else {
                position+=diff*(budget/distance);
                budget=0;
            }
        }
        if (moving && next>=route.size()) {
            route.assign(1,position);
            next=1;
            moving=false;
        }
        return false;
    }
};

bool pickFloor(const Model& model,vec3 origin,vec3 direction,vec3& point) {
    float nearest=std::numeric_limits<float>::max();
    const Triangle* hit=nullptr;
    for (const auto& t:model.triangles) {
        float distance=0;
        if (rayTriangle(t,origin,direction,distance) && distance<nearest) {
            nearest=distance;
            hit=&t;
        }
    }
    if (!hit) return false;
    const vec3 normal=glm::normalize(glm::cross(hit->b-hit->a,hit->c-hit->a));
    if (std::abs(normal.y)<.65f) return false;
    point=origin+direction*nearest;
    return true;
}

class PoolRoutes {
    std::vector<vec3> points;
    std::vector<std::vector<std::size_t>> links;

    std::size_t closest(vec3 point) const {
        std::size_t result=points.size();
        float distance=.80f;
        for (std::size_t i=0;i<points.size();++i) {
            if (std::abs(points[i].y-point.y)>.25f) continue;
            const float d=glm::length(points[i]-point);
            if (d<distance) { distance=d; result=i; }
        }
        return result;
    }
public:
    explicit PoolRoutes(const fs::path& file) {
        std::ifstream input(file);
        std::size_t n,m;
        if (!(input>>n>>m) || !n || n>100000 || m>400000)
            throw std::runtime_error("Falta rutas_pool.txt en la carpeta del proyecto.");
        points.resize(n);
        links.resize(n);
        for (auto& point:points)
            if (!(input>>point.x>>point.y>>point.z)) throw std::runtime_error("Punto de ruta inválido.");
        for (std::size_t i=0;i<m;++i) {
            std::size_t a,b;
            if (!(input>>a>>b) || a>=n || b>=n) throw std::runtime_error("Enlace de ruta inválido.");
            links[a].push_back(b);
            links[b].push_back(a);
        }
    }
    std::vector<vec3> route(vec3 from,vec3 to) const {
        const auto begin=closest(from),end=closest(to),n=points.size();
        if (begin==n || end==n) return {};
        std::vector<float> cost(n,std::numeric_limits<float>::infinity());
        std::vector<std::size_t> parent(n,n);
        using Item=std::pair<float,std::size_t>;
        std::priority_queue<Item,std::vector<Item>,std::greater<Item>> queue;
        cost[begin]=0;
        queue.emplace(0,begin);
        while (!queue.empty()) {
            const auto [total,node]=queue.top();
            queue.pop();
            if (total>cost[node]) continue;
            if (node==end) break;
            for (const auto neighbor:links[node]) {
                const float next=total+glm::length(points[node]-points[neighbor]);
                if (next>=cost[neighbor]) continue;
                cost[neighbor]=next;
                parent[neighbor]=node;
                queue.emplace(next,neighbor);
            }
        }
        if (!std::isfinite(cost[end])) return {};
        std::vector<vec3> result{to};
        for (auto node=end;;node=parent[node]) {
            result.push_back(points[node]);
            if (node==begin) break;
        }
        result.push_back(from);
        std::reverse(result.begin(),result.end());
        return result;
    }
};

int main(int argc,char** argv) {
    try {
        const fs::path assets=argc>1?fs::path(argv[1]):fs::path("assets");
        if (!glfwInit()) throw std::runtime_error("GLFW no inició.");
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
        glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
        GLFWwindow* window=glfwCreateWindow(1200,760,"Pool UNT",nullptr,nullptr);
        if (!window) throw std::runtime_error("No se pudo crear una ventana OpenGL 3.3.");
        glfwMakeContextCurrent(window);
        glfwSwapInterval(1);
        glEnable(GL_DEPTH_TEST);
        const GLuint p=program();
        const Model pool=loadModel(assets/"entorno"/"Pool de Aulas - UNT.glb",true);
        const Walls walls(pool.triangles);
        std::array<Avatar,6> avatars{{
            {"Enzo",1.72f},{"Renzo",1.72f},{"Fabrizio",1.75f},
            {"Akemi",1.56f},{"Gustavo",1.65f},{"Frank",1.70f}
        }};
        for (auto& a:avatars)
            a.model=loadModel(assets/"avatars"/(a.name+"_Final.glb"),false);
        // Puntos comprobados en el GLB del Pool: X, altura, Z.
        const std::array<vec3,6> start{{
            {-5.8f,0.0f,1.2f},     // Enzo, galería frente al aula A1
            {6.0f,0.0f,1.2f},      // Renzo, galería frente al aula A2
            {18.6f,0.0f,1.2f},     // Fabrizio, galería frente al aula A3
            {-20.3f,.005f,-1.3f},  // Akemi, galería frente al aula B2
            {-10.1f,-.0758f,8.f},  // Gustavo, conexión a vereda posterior
            {9.4f,-.132f,-29.4f}   // Frank, explanada del parque
        }};
        for (std::size_t i=0;i<avatars.size();++i) {
            vec3 floor;
            const vec3 rayStart=start[i]+vec3(0,.40f,0);
            const bool found=pickFloor(pool,rayStart,vec3(0,-1,0),floor);
            avatars[i].place(found && std::abs(floor.y-start[i].y)<.14f?floor:start[i]);
        }
        const float extent=std::max(1.f,glm::length(pool.maximum-pool.minimum));
        vec3 eye;
        float yaw=0, pitch=0;
        auto focus=[&](vec3 position){
            eye=position+vec3(-2.8f,1.55f,.25f);
            const vec3 direction=glm::normalize(position+vec3(0,1.f,0)-eye);
            yaw=glm::degrees(std::atan2(direction.z,direction.x));
            pitch=glm::degrees(std::asin(direction.y));
        };
        focus(avatars[0].position);
        const fs::path voiceDir=assets.parent_path()/".voz";
        fs::create_directories(voiceDir);
        const auto reply=[&](const std::string& message){
            const auto temporary=voiceDir/"respuesta.tmp";
            { std::ofstream output(temporary); output << message << '\n'; }
            fs::rename(temporary,voiceDir/"respuesta.txt");
        };
        const PoolRoutes navigation(assets.parent_path()/"rutas_pool.txt");
        const std::array<std::string,6> ids{{"A1","A2","A3","B2","VEREDA","PARQUE"}};
        const std::array<std::string,6> labels{{"el aula A uno","el aula A dos","el aula A tres",
                                              "el aula B dos","la vereda posterior","el parque"}};
        double then=glfwGetTime(), oldX=0, oldY=0;
        bool wasLeft=false, wasRight=false, wasEnter=false, wasT=false, wasF=false;
        constexpr double quakeSeconds=8.0;
        double quakeStart=-quakeSeconds;
        std::size_t selected=0;
        auto down=[&](int key){return glfwGetKey(window,key)==GLFW_PRESS;};
        while (!glfwWindowShouldClose(window)) {
            glfwPollEvents();
            if (down(GLFW_KEY_ESCAPE)) glfwSetWindowShouldClose(window,GLFW_TRUE);
            const double now=glfwGetTime();
            const float dt=std::min(.05f,static_cast<float>(now-then));
            then=now;
            const bool t=down(GLFW_KEY_T);
            if (t && !wasT) quakeStart=now-quakeStart<quakeSeconds?now-quakeSeconds:now;
            wasT=t;
            for (std::size_t i=0;i<avatars.size();++i)
                if (down(GLFW_KEY_1+static_cast<int>(i))) selected=i;
            const bool f=down(GLFW_KEY_F);
            if (f && !wasF) focus(avatars[selected].position);
            wasF=f;
            double mx,my; glfwGetCursorPos(window,&mx,&my);
            const bool right=glfwGetMouseButton(window,GLFW_MOUSE_BUTTON_RIGHT)==GLFW_PRESS;
            if (right && wasRight) {
                yaw+=static_cast<float>(mx-oldX)*.18f;
                pitch=std::clamp(pitch-static_cast<float>(my-oldY)*.18f,-89.f,89.f);
            }
            wasRight=right; oldX=mx; oldY=my;
            const float y=glm::radians(yaw), q=glm::radians(pitch);
            const vec3 front=glm::normalize(vec3(std::cos(y)*std::cos(q),std::sin(q),std::sin(y)*std::cos(q)));
            const vec3 side=glm::normalize(glm::cross(front,vec3(0,1,0)));
            const float stride=dt*4.f*(down(GLFW_KEY_LEFT_CONTROL)?3.f:1.f);
            if (down(GLFW_KEY_W)) eye+=front*stride;
            if (down(GLFW_KEY_S)) eye-=front*stride;
            if (down(GLFW_KEY_D)) eye+=side*stride;
            if (down(GLFW_KEY_A)) eye-=side*stride;
            if (down(GLFW_KEY_E)) eye.y+=stride;
            if (down(GLFW_KEY_Q)) eye.y-=stride;
            int w,h,ww,wh;
            glfwGetFramebufferSize(window,&w,&h);
            glfwGetWindowSize(window,&ww,&wh);
            if (w<1 || h<1 || ww<1 || wh<1) continue;
            const double elapsed=now-quakeStart;
            const bool quake=elapsed>=0 && elapsed<quakeSeconds;
            const float envelope=quake?static_cast<float>(std::min(1.0,elapsed/.25)*(1-elapsed/quakeSeconds)):0.f;
            const float phase=quake?static_cast<float>(elapsed):0.f;
            const vec3 vibration=envelope*vec3(.065f*std::sin(29.f*phase),.035f*std::sin(37.f*phase),
                                              .05f*std::sin(23.f*phase));
            const vec3 viewEye=eye+vibration;
            const vec3 target=viewEye+front+side*(.017f*envelope*std::sin(31.f*phase));
            const mat4 view=glm::lookAt(viewEye,target,vec3(0,1,0));
            const mat4 projection=glm::perspective(glm::radians(56.f),float(w)/h,.02f,extent*12.f+100.f);
            const auto incoming=voiceDir/"orden.txt";
            if (std::ifstream input{incoming}; input) {
                std::string name,command;
                input>>name>>command;
                input.close();
                fs::remove(incoming);
                const auto agent=std::find_if(avatars.begin(),avatars.end(),[&](const Avatar& a){
                    return a.name==name;
                });
                const auto destination=std::find(ids.begin(),ids.end(),command);
                if (agent==avatars.end()) {
                    reply("Indica un integrante del grupo.");
                } else if (command=="DETENER") {
                    agent->place(agent->position);
                    reply(name+" se detuvo.");
                } else if (destination==ids.end()) {
                    reply("Destino desconocido.");
                } else {
                    const auto i=static_cast<std::size_t>(destination-ids.begin());
                    if (glm::length(agent->position-start[i])<.15f) {
                        agent->place(agent->position);
                        reply(name+" ya está en "+labels[i]+".");
                    } else {
                        auto planned=navigation.route(agent->position,start[i]);
                        if (planned.empty()) {
                            reply("No hay una ruta del primer piso para "+name+" desde su posición actual.");
                        } else {
                            agent->route=std::move(planned);
                            agent->next=1;
                            if (!agent->moving) agent->walkTime=0;
                            agent->moving=true;
                            agent->voiceDestination=labels[i];
                            reply(name+" va hacia "+labels[i]+".");
                        }
                    }
                }
            }
            Avatar& active=avatars[selected];
            const bool left=glfwGetMouseButton(window,GLFW_MOUSE_BUTTON_LEFT)==GLFW_PRESS;
            if (left && !wasLeft && !right) {
                const glm::vec4 viewport(0,0,w,h);
                const vec3 near=glm::unProject(vec3(mx*w/ww,(wh-my)*h/wh,0),view,projection,viewport);
                const vec3 far=glm::unProject(vec3(mx*w/ww,(wh-my)*h/wh,1),view,projection,viewport);
                vec3 point;
                if (pickFloor(pool,near,glm::normalize(far-near),point)) {
                    if (active.route.empty() || down(GLFW_KEY_LEFT_SHIFT)) {
                        active.place(point);
                    }
                    else if (!active.moving) active.route.push_back(point);
                    std::cout << active.name << " punto " << active.route.size()
                              << ": " << point.x << ", " << point.y << ", " << point.z << '\n';
                }
            }
            wasLeft=left;
            const bool enter=down(GLFW_KEY_ENTER);
            if (enter && !wasEnter && !active.moving && active.next<active.route.size()) {
                active.walkTime=0;
                active.moving=true;
            }
            wasEnter=enter;
            const std::string title="Pool UNT | "+active.name+" | puntos: "+std::to_string(active.route.size())+(quake?" | TEMBLOR activo [T]":" | T: temblor | F: enfocar");
            glfwSetWindowTitle(window,title.c_str());
            glViewport(0,0,w,h);
            glClearColor(.105f,.135f,.175f,1);
            glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            glUseProgram(p);
            glUniformMatrix4fv(glGetUniformLocation(p,"view"),1,GL_FALSE,glm::value_ptr(view));
            glUniformMatrix4fv(glGetUniformLocation(p,"projection"),1,GL_FALSE,glm::value_ptr(projection));
            glUniform1i(glGetUniformLocation(p,"albedo"),0);
            draw(pool,p,mat4(1));
            for (auto& a:avatars) {
                if (a.route.empty()) continue;
                const bool voiceRoute=!a.voiceDestination.empty();
                if (a.move(dt,walls)) {
                    const std::string message=a.name+" se detuvo ante una pared u obstáculo.";
                    std::cout << message << '\n';
                    if (voiceRoute) reply(message);
                }
                if (!a.moving && !a.voiceDestination.empty()) {
                    reply(a.name+" llegó al destino: "+a.voiceDestination+".");
                    a.voiceDestination.clear();
                }
                const vec3 pivot((a.model.minimum.x+a.model.maximum.x)*.5f,a.model.minimum.y,
                                 (a.model.minimum.z+a.model.maximum.z)*.5f);
                mat4 pose=glm::translate(mat4(1),a.position+vec3(0,.008f,0));
                pose=glm::rotate(pose,a.heading,vec3(0,1,0));
                pose=glm::scale(pose,vec3(a.height/(a.model.maximum.y-a.model.minimum.y)));
                draw(a.model,p,glm::translate(pose,-pivot),a.walkTime,a.moving);
            }
            glfwSwapBuffers(window);
        }
        glfwDestroyWindow(window);
        glfwTerminate();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
