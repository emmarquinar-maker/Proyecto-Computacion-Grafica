# PoolUNT · Gemelo digital para emergencias

Proyecto final de **Computación Gráfica (CG2026)** de la Universidad Nacional de Trujillo.

PoolUNT representa el Pool de Aulas de la UNT en un entorno interactivo desarrollado con C++ y OpenGL. Permite simular incendios y temblores, visualizar rutas de evacuación, modificar obstáculos y dar órdenes por texto o voz a los avatares del equipo.

> Prototipo académico para explorar escenarios de evacuación. No constituye una certificación de seguridad.

## Integrantes

| Integrante | Aporte |
|---|---|
| Akemi | Elaboración inicial del informe técnico. |
| Enzo | Integración del proyecto, revisión del informe y pruebas en Archcraft. |
| Fabrizio | Apoyo en el modelado del Pool de Aulas. |
| Frank | Preparación de los avatares finales integrados al proyecto. |
| Gustavo | Apoyo al equipo en el uso de Blender. |
| Renzo | Apoyo al equipo en el uso de Blender. |

## Código y recursos

El proyecto ejecutable está en [`repo/`](repo/). Las dependencias y las instrucciones detalladas se encuentran en la [guía del proyecto](repo/README.md).

| Archivo o carpeta | Contenido |
|---|---|
| [`repo/src/`](repo/src/) | Código C++ del simulador. |
| [`repo/assets/entorno/`](repo/assets/entorno/) | Modelo 3D del Pool de Aulas. |
| [`repo/assets/avatars/`](repo/assets/avatars/) | Los seis avatares finales en formato GLB. |
| [`repo/rutas_pool.txt`](repo/rutas_pool.txt) | Configuración de navegación y destinos. |
| [`repo/voz.py`](repo/voz.py) | Interfaz para órdenes por texto y micrófono. |
| [`repo/pruebas/verificar.py`](repo/pruebas/verificar.py) | Script de verificación del proyecto. |

## Arranque en Linux

Después de instalar las dependencias indicadas en la [guía del proyecto](repo/README.md), ejecuta:

```bash
git clone https://github.com/emmarquinar-maker/Proyecto-Computacion-Grafica.git
cd Proyecto-Computacion-Grafica/repo
make Release
./build/PoolUNT
```

Ejecuta el programa desde `repo/` para que encuentre `rutas_pool.txt` y los recursos. Para probar órdenes escritas con el simulador abierto, abre una segunda terminal en `repo/` y ejecuta `python3 voz.py --texto`. La captura por micrófono usa Vosk. El intérprete también admite reglas locales para procesar órdenes sin Ollama.

## Controles de emergencia

| Tecla | Acción |
|---|---|
| `T` | Activa un temblor e inicia la evacuación. |
| `I` | Activa un incendio e inicia la evacuación. |
| `B` + clic | Coloca o mueve un obstáculo. |
| `R` | Muestra u oculta las rutas. |

## Documentación de la entrega

El informe técnico, el inventario de recursos 3D, la bitácora, el informe experimental, el video y el registro de contribuciones se entregan por separado. La procedencia de los modelos se describe en el inventario de recursos 3D.
