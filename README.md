# Sistema de Gestión de un Laboratorio de Mecatrónica

Proyecto final de Taller de Mecatrónica (ITLA).

- **Estudiante:** Josías Bautista
- **Matrícula:** 2026-0293
- **Lenguaje:** C (estándar C11) con SQLite 3.54.1
- **Entorno:** Windows 11, GCC 15.2.0 (MSYS2 UCRT64), Visual Studio Code, Git y GitHub

## Descripción

Aplicación de consola para administrar un laboratorio de mecatrónica: registra los equipos y máquinas (robots, cobots, PLC, impresoras 3D y otros), controla el inventario de componentes y materiales, guarda el historial de movimientos de entrada y salida, registra los mantenimientos de cada equipo y genera reportes. La información se guarda en una base de datos SQLite, por lo que permanece disponible entre ejecuciones.

## Funcionalidades

| Módulo | Qué permite |
|---|---|
| **Equipos** | Registrar, listar, buscar por nombre, ver detalle, actualizar, cambiar el estado (Operativo, En mantenimiento, Fuera de servicio) y eliminar. |
| **Inventario** | Registrar productos (con existencia inicial), listar, buscar por nombre o código, ver detalle, actualizar y eliminar. Categorías y unidades de medida en listas fijas; cantidades con hasta 3 decimales (enteras para Pieza, Rollo y Paquete); stock mínimo. |
| **Movimientos de inventario** | Registrar entradas, salidas y devoluciones de material, con motivo, fecha y vínculo opcional a un equipo o a un mantenimiento. Las existencias se actualizan solas y nunca quedan negativas. Historial de cada producto. |
| **Mantenimiento** | Registrar mantenimientos (preventivo o correctivo) con fecha, descripción, observaciones y técnico; consultar el historial de cada equipo o de todos. |
| **Reportes** | Equipos por estado; existencias del inventario; productos por debajo del stock mínimo; movimientos por producto y/o rango de fechas; historial de mantenimiento; materiales utilizados por equipo o por mantenimiento. |
| **Datos de demostración** | Carga equipos, productos, mantenimientos y movimientos de ejemplo (sin duplicarlos si ya están cargados). |

## Requisitos

- Windows 11 (el entorno en el que se probó).
- GCC de MSYS2 UCRT64 con su carpeta `C:\msys64\ucrt64\bin` en el `PATH`. Para instalarlo: desde https://www.msys2.org, abrir la terminal «MSYS2 UCRT64» y ejecutar `pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-gdb`.
- No hace falta instalar SQLite: se incluye su código fuente (versión *amalgamation* 3.54.1, en `lib/sqlite`) y se compila junto con el programa.

## Compilar y ejecutar

Desde la raíz del proyecto, en PowerShell:

```
mkdir build
```
```
gcc -c -O2 -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION lib/sqlite/sqlite3.c -o build/sqlite3.o
```
```
gcc -std=c11 -Wall -Wextra -g -Ilib/sqlite src/main.c src/db.c src/esquema.c src/utils.c src/equipos.c src/mantenimiento.c src/inventario.c src/movimientos.c src/reportes.c src/datos_demo.c build/sqlite3.o -o build/lab.exe
```
```
.\build\lab.exe
```

El segundo comando (compilar SQLite) se hace una sola vez; tarda unos segundos. En Visual Studio Code también se puede usar `Ctrl+Shift+B` (tarea «2. Compilar proyecto»; la tarea 1 compila SQLite).

La base de datos se crea sola en `data/laboratorio.db` la primera vez que se ejecuta el programa (y también la carpeta `data` si no existe).

## Primer uso

1. Ejecutar el programa y elegir la opción **6) Datos de demostración** para cargar un ejemplo completo (5 equipos, 7 productos, 4 mantenimientos y 14 movimientos).
2. Recorrer los módulos desde el menú principal. En cualquier pregunta de ID, escribir `0` cancela. Al editar, Enter conserva el valor actual y `-` borra un dato opcional.
3. Las fechas se escriben como `DD/MM/AAAA`.

## Estructura del proyecto

```
├─ src/
│  ├─ main.c            menú principal
│  ├─ db.c / db.h       abre la base, activa las claves foráneas y crea el esquema
│  ├─ esquema.c / .h    el esquema SQL como texto (copia de docs/schema.sql)
│  ├─ utils.c / .h      lectura validada de texto, enteros, fechas y cantidades
│  ├─ equipos.c / .h
│  ├─ inventario.c / .h
│  ├─ movimientos.c / .h
│  ├─ mantenimiento.c / .h
│  ├─ reportes.c / .h
│  └─ datos_demo.c / .h
├─ lib/sqlite/          sqlite3.c y sqlite3.h (SQLite 3.54.1, amalgamation)
├─ docs/
│  ├─ schema.sql        esquema completo de la base de datos
│  ├─ pruebas.md        guion de pruebas con resultados
│  └─ guia-explicacion.md  guía para explicar cómo funciona el programa
├─ data/                aquí se crea laboratorio.db
├─ .vscode/tasks.json   tareas de compilación
└─ build/               archivos compilados (no se sube a Git)
```

## Base de datos

Cuatro tablas: `equipos`, `productos`, `mantenimientos` y `movimientos`, con cuatro índices y trece triggers. El detalle está en `docs/schema.sql`.

- Un equipo tiene muchos mantenimientos; un producto tiene muchos movimientos; un movimiento puede vincularse a un equipo o a un mantenimiento.
- Las **claves foráneas** están activadas en cada conexión y usan `ON DELETE RESTRICT`: no se puede eliminar un equipo con mantenimientos o movimientos, ni un producto con movimientos.
- Si un movimiento tiene mantenimiento, su equipo debe coincidir con el del mantenimiento (clave foránea compuesta).
- Las **cantidades se guardan como enteros en milésimas** (2.5 se guarda como 2500), para evitar errores de redondeo de los números decimales.
- Los **triggers** hacen cumplir las reglas del negocio: actualizan la existencia con cada movimiento, impiden salidas mayores a la existencia, impiden devolver más de lo retirado, rechazan fechas futuras, exigen enteros en Pieza, Rollo y Paquete, mantienen el historial de movimientos inmutable y bloquean el cambio de unidad de un producto con movimientos.
- Una **devolución** es una entrada marcada como tal y vinculada a un equipo; el reporte de materiales utilizados resta solo las devoluciones.

## Validaciones y seguridad

- Todas las consultas con datos del usuario usan **sentencias preparadas con parámetros enlazados** (`sqlite3_prepare_v2`, `sqlite3_bind_*`, `sqlite3_step`, `sqlite3_finalize`); nunca se concatenan datos en el SQL.
- La entrada del teclado se lee con funciones propias que limitan el tamaño del texto y validan números (`strtol`), fechas reales (incluidos años bisiestos) y cantidades.
- Las operaciones de varios pasos (por ejemplo, registrar un producto con su existencia inicial o cargar los datos de demostración) se ejecutan dentro de una **transacción**: o se guardan completas o no se guarda nada.
- Se revisa el resultado de cada llamada a SQLite y se liberan los recursos.

## Pruebas

- `docs/pruebas.md` contiene el guion de pruebas manuales (unos 45 casos) con sus resultados.
- Además se ejecutó una prueba automática de robustez: sesiones aleatorias con entradas deliberadamente incorrectas bajo AddressSanitizer y UBSan, comprobando al final la integridad de la base y la coherencia de las existencias.

## Limitaciones conocidas

- Está pensado para un solo usuario a la vez; no incluye autenticación ni interfaz gráfica.
- Los mantenimientos no se pueden editar ni eliminar una vez registrados, y los movimientos nunca (el historial es inmutable por diseño).
- Las validaciones de «fecha no futura» usan el reloj del equipo.
- La búsqueda no distingue mayúsculas de minúsculas solo en letras sin tilde.
- Las columnas de las tablas se alinean por bytes, así que un nombre con tildes puede verse algo desalineado.
- Probado en Windows 11 con GCC 15.2.0 y SQLite 3.54.1.

## Herramientas y créditos

- SQLite (dominio público), usado en su versión *amalgamation*, y el tutorial «SQLite en C con VS Code (CRUD)» proporcionado por el profesor como referencia técnica.
- Visual Studio Code, GCC y GDB (MSYS2), Git y GitHub.
