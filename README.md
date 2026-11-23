# Gemelo Digital Inteligente para Emergencias

Proyecto Final de **Computación Gráfica (CG2026)**.

Sistema gráfico interactivo en C++ y OpenGL que representa una instalación real, simula emergencias, evalúa rutas de evacuación y permite comunicarse por voz con avatares digitalizados de los integrantes.

> Es una herramienta académica. No constituye una certificación de seguridad.

## Integrantes

| Integrante | Avatar | Módulos a cargo |
| --- | --- | --- |
| Akemi | [completar] | [completar] |
| Frank | [completar] | [completar] |
| Enzo | [completar] | [completar] |
| Renzo | [completar] | [completar] |
| Fabrizio | [completar] | [completar] |
| Gustavo | [completar] | [completar] |

## Entorno reconstruido

- **Lugar:** [edificio o instalación elegida]
- **Ambientes conectados:** [mínimo 3]
- **Rutas alternativas:** [mínimo 2]
- **Método de reconstrucción:** [fotogrametría, escaneo o modelado con mediciones propias]

## Tecnologías y dependencias

| Dependencia | Para qué se usa | Por qué se eligió |
| --- | --- | --- |
| C++ [versión] | Lenguaje principal | Requisito del curso |
| OpenGL 3.3 Core | API gráfica | Requisito del curso |
| GLFW | Ventana y entrada | [completar] |
| GLAD | Cargador de OpenGL | [completar] |
| GLM | Matemática (matrices, vectores) | [completar] |
| Assimp | Importar modelos | [completar] |
| [STT / TTS / IA] | [completar] | [completar] |

## Requisitos

- Sistema operativo: [Windows / Linux]
- Compilador: [Visual Studio 2022 / g++ / etc.]
- CMake [versión], si se usa

## Cómo compilar y ejecutar

```
git clone https://github.com/emmarquinar-maker/Proyecto-Computacion-Grafica.git
cd Proyecto-Computacion-Grafica
[comandos de compilación]
[comando para ejecutar]
```

## Configuración de servicios externos

Las claves de API **no se suben al repositorio**. Cada integrante crea un archivo `.env` local (ignorado por Git) con:

```
STT_API_KEY=...
IA_API_KEY=...
TTS_API_KEY=...
```

El sistema tiene una **modalidad sin servicios externos** para que siga funcionando si falla la red: [explicar cómo activarla].

## Controles

| Tecla / acción | Función |
| --- | --- |
| [completar] | [completar] |

## Estructura del repositorio

```
src/        Código fuente C++ por módulos
shaders/    Shaders GLSL (.vert, .frag)
assets/     Modelos y texturas
docs/       Informes, bitácora de campo y mediciones
```

## Módulos

Renderizador, escena y recursos, animación, física y colisiones, navegación, simulación, interfaz, entrada de audio, STT, orquestador de IA, TTS, visemas y métricas.

## Estado del proyecto

- [ ] Reconstrucción del entorno
- [ ] Avatares con 20 articulaciones
- [ ] Pipeline gráfico e inspector de vértices
- [ ] Iluminación y texturas
- [ ] Simulación y navegación
- [ ] STT, IA, TTS y sincronización labial
- [ ] Informes y video

## Recursos y licencias

Procedencia, licencias y autorizaciones de los recursos 3D: ver `docs/`.
