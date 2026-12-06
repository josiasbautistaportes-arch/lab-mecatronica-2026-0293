# Guion de pruebas: Sistema de Gestión de un Laboratorio de Mecatrónica

Estudiante: Josías Bautista · Matrícula 2026-0293

**Entorno de prueba:** Windows 11 · GCC 15.2.0 (MSYS2 UCRT64) · SQLite 3.54.1 

**Cómo usarlo.** Ejecuta el programa desde la raíz del proyecto (`.\build\lab.exe`) y sigue los casos en orden. Antes de empezar, borra la base de trabajo para partir de cero: `Remove-Item data\laboratorio.db`. Anota **OK** o **FALLA** en la última columna y, si algo falla, escribe qué viste en Observaciones.

## 1. General

| ID | Qué hacer | Resultado esperado | Resultado |
|---|---|---|---|
| G1 | Ejecutar el programa por primera vez | Se crea `data\laboratorio.db` y aparece el menú principal con las tildes bien | |
| G2 | En el menú escribir `abc`, `9` y Enter vacío | Rechaza cada uno y vuelve a pedir la opción | |
| G3 | Salir con `0` y volver a abrir el programa | Muestra «Hasta luego.» y los datos siguen guardados al reabrir | |

## 2. Equipos (menú 1)

| ID | Qué hacer | Resultado esperado | Resultado |
|---|---|---|---|
| E1 | Registrar un cobot con todos los datos y serie `SN-001` | «Equipo registrado con ID 1» | |
| E2 | Registrar otro equipo con la serie `sn-001` | Mensaje de número de serie duplicado; no se crea | |
| E3 | Registrar dos equipos sin número de serie | Ambos se guardan | |
| E4 | En un registro, escribir tipo `9` y fecha `31/02/2025` | Rechaza ambos y vuelve a preguntar | |
| E5 | Listar, buscar `COBOT` (mayúsculas) y ver detalle | Muestra el equipo en los tres casos | |
| E6 | Actualizar: Enter en casi todo, `-` en la marca, ubicación nueva | La marca queda vacía, la ubicación cambia y se actualiza la fecha de actualización | |
| E7 | Cambiar el estado a «En mantenimiento» y repetir el mismo | La segunda vez dice que ya tiene ese estado | |
| E8 | Eliminar un equipo sin historial | Pide confirmación (S/N) y lo elimina | |
| E9 | Eliminar un equipo con mantenimientos o movimientos | Lo bloquea y explica el motivo | |

## 3. Inventario (menú 2)

| ID | Qué hacer | Resultado esperado | Resultado |
|---|---|---|---|
| I1 | Registrar un sensor en Pieza con existencia `2.5`, luego `20` | Rechaza `2.5` (solo enteros) y acepta `20` | |
| I2 | Registrar un cable en Metro, mínimo `1,5`, existencia `25.125` | Lo acepta | |
| I3 | Registrar un producto con un código ya usado, en minúsculas | Mensaje de código duplicado; no se crea nada | |
| I4 | Listar, buscar por nombre, buscar por código y ver detalle | Muestra la existencia con su unidad (por ejemplo `25.125 Metro`) | |
| I5 | Actualizar un producto con movimientos | Avisa que la unidad no se puede cambiar | |
| I6 | Eliminar un producto con movimientos y otro sin movimientos | El primero se bloquea; el segundo se elimina tras confirmar | |

## 4. Mantenimiento (menú 4)

| ID | Qué hacer | Resultado esperado | Resultado |
|---|---|---|---|
| T1 | Registrar un mantenimiento dejando la fecha vacía | Usa la fecha de hoy | |
| T2 | Fecha `01/01/2100` y luego `30/02/2026` | Rechaza ambas | |
| T3 | Dejar la descripción vacía | Dice que es obligatoria | |
| T4 | Elegir un ID de equipo que no existe (`99`) | Mensaje de que no existe | |
| T5 | Historial de un equipo con mantenimientos y de otro sin ninguno | Del más reciente al más antiguo; el segundo indica que no tiene | |
| T6 | Listar todos los mantenimientos | Tabla con el equipo de cada uno | |

## 5. Movimientos (menú 3)

| ID | Qué hacer | Resultado esperado | Resultado |
|---|---|---|---|
| M1 | Entrada de 5 piezas con motivo «Compra» | Muestra resumen, pide S/N y la existencia sube 5 | |
| M2 | Salida mayor que la existencia | «Existencias insuficientes» y muestra cuánto hay | |
| M3 | Salida con fecha `01/01/2100`, luego Enter | Rechaza la fecha futura; Enter usa hoy | |
| M4 | Salida vinculada a un mantenimiento | Copia el equipo del mantenimiento y descuenta la existencia | |
| M5 | Salida de un producto con existencia 0 | «No hay existencias de este producto» | |
| M6 | Llegar al resumen y responder `N` | «Operación cancelada»; no se registra | |
| M7 | Devolución: en el vínculo escribir `1` | No lo permite (el vínculo es obligatorio) | |
| M8 | Devolución mayor a lo retirado para ese equipo | La rechaza e indica cuánto se retiró | |
| M9 | Devolución válida | La existencia sube y en el historial aparece «(devolución)» | |
| M10 | Historial de un producto | Más reciente primero; `+` en entradas y `-` en salidas | |

## 6. Datos de demostración (menú 6) y reportes (menú 5)

Para estos casos usa una base nueva (`Remove-Item data\laboratorio.db`).

| ID | Qué hacer | Resultado esperado | Resultado |
|---|---|---|---|
| D1 | Menú 6: responder `x` y luego `S` | Pide S o N; luego carga los datos (5 equipos, 7 productos, 4 mantenimientos y 14 movimientos) | |
| D2 | Repetir el menú 6 | «Ya están cargados»; no agrega nada | |
| D3 | En una base nueva, menú 6 y responder `N` | «Operación cancelada»; no se agrega nada | |
| R1 | Reporte 1: equipos por estado | 3 operativos, 1 en mantenimiento, 1 fuera de servicio; total 5 | |
| R2 | Reporte 2: existencias | 7 productos; 2 marcados «BAJO MÍNIMO» | |
| R3 | Reporte 3: bajo el stock mínimo | Arduino Uno R3 y Sensor infrarrojo | |
| R4 | Reporte 4: sin filtros; noviembre 2026 (`01/11/2026` a `30/11/2026`); fechas invertidas | 14 movimientos; 4 movimientos; mensaje de rango inválido | |
| R5 | Reporte 5: historial de todos y de un equipo | 4 mantenimientos en total; el equipo elegido muestra solo los suyos | |
| R6 | Reporte 6: materiales por equipo y por mantenimiento | Robot ABB: retirado 2, devuelto 1, usado 1 Pieza; cable del PLC: 3.25 Metro; filamento: 0.5 Kilogramo | |

## 7. Copia limpia del repositorio

| ID | Qué hacer | Resultado esperado | Resultado |
|---|---|---|---|
| C1 | Clonar el repositorio en otra carpeta sin tildes, compilar SQLite una vez (`gcc -c -O2 -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION lib/sqlite/sqlite3.c -o build/sqlite3.o`, creando antes la carpeta `build`), compilar el proyecto y ejecutar | Compila sin avisos, arranca y crea su propia base | |
| C2 | En el repositorio original, `git status` y `git log --oneline` | Árbol limpio y el último commit igual al de GitHub | |

