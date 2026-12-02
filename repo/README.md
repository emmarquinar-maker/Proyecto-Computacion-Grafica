# Pool UNT para Linux

## Compilación y ejecución

En Archcraft, instala las dependencias del sistema si faltan:

```bash
sudo pacman -S --needed gcc make cmake ninja glm glfw assimp stb
```

Abre `PoolUNT.cbp` en Code::Blocks, selecciona Release y pulsa F9. También puedes
abrir una terminal en esta carpeta y ejecutar:

```bash
make Release
./build/PoolUNT
```

Ejecuta desde esta carpeta para que el programa encuentre `assets/` y
`rutas_pool.txt`. Los shaders GLSL 330 están definidos en `src/main.cpp` junto con
la lógica de renderizado. Los avatares contienen texturas incrustadas.

## Controles

- 1–6 selecciona Enzo, Renzo, Fabrizio, Akemi, Gustavo y Frank.
- F enfoca al seleccionado. WASD mueve la cámara y Q/E cambia su altura.
- Mantén el botón derecho y mueve el ratón para mirar.
- Clic izquierdo agrega un punto de ruta. Enter inicia el movimiento.
- Shift izquierdo + clic izquierdo recoloca al avatar.
- T activa o cancela ocho segundos de vibración visual.
- Esc cierra la aplicación.

## Entradas escritas y voz local

Con la aplicación abierta, ejecuta en esta carpeta `python3 voz.py --texto`.
Prueba «Enzo, ve al aula A dos» o «Frank, detente». Los destinos son
A1, A2, A3, B2, vereda posterior y parque.

Para el modo micrófono, instala `python portaudio espeak-ng` con pacman.
Usa `python3 -m venv .venv` y `.venv/bin/python -m pip install vosk sounddevice`.
Extrae el modelo [vosk-model-small-es-0.42](https://alphacephei.com/vosk/models)
junto a `voz.py`. Ejecuta `.venv/bin/python voz.py` y pulsa Enter para grabar.
eSpeak NG lee la respuesta si está disponible.

## Pruebas de componentes

`python3 pruebas/verificar.py` necesita g++ y Python. Extrae la lógica de
colisión y rutas del fuente real, la compila con tipos vectoriales de prueba
y guarda los CSV y datos de GLB en `resultados/`. La ejecución gráfica
completa y el micrófono se verifican aparte en el equipo de sustentación.
