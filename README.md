# AI Vocal Purity 0.1 (fuente; aún sin compilar ni probar)

## Compilar en GitHub (sin instalar nada)
1. Crea un repositorio nuevo y sube todo este contenido, incluida la carpeta oculta `.github`.
2. Actions > Build VST3. Con palomita verde, descarga `AIVocalPurity-VST3`.

## Compilar en Windows
Visual Studio 2022 (C++ y "C++ Clang tools"), CMake y Git:

    cmake -B build -T ClangCL
    cmake --build build --config Release

## Instalar
Copia `AI Vocal Purity.vst3` a `C:\Program Files\Common Files\VST3` y vuelve a escanear en tu DAW.

## Probar
Graba voz con ventilador o aire encendido, inserta el plugin, compara con BYPASS.
Prueba 44.1, 48 y 96 kHz, mono y estéreo.

## Límites
- IA: RNNoise (licencia BSD-3; incluye su aviso de licencia si distribuyes el plugin).
- Reduce bien ruido constante (ventilador, aire, siseo). Separa mal otras voces de fondo y no está garantizado con zumbidos.
- La red trabaja a 48 kHz: por encima de 24 kHz no se conserva contenido.
- Latencia aproximada de 20 ms, reportada al DAW.
- Pendiente: nombres de presets propios dentro del menú (se guardan como archivos .purity) y análisis de ruido manual.
