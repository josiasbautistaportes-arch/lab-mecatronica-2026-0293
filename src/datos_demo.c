#include <stdio.h>
#include "datos_demo.h"
#include "utils.h"

/* Atajos para escribir el SQL: buscan por la serie o el codigo de demostracion. */
#define EQ(n)    "(SELECT id FROM equipos WHERE numero_serie = 'DEMO-EQ-" n "')"
#define PR(c)    "(SELECT id FROM productos WHERE codigo = 'DEMO-" c "')"
#define MT(n, f) "(SELECT id FROM mantenimientos WHERE equipo_id = " EQ(n) " AND fecha = '" f "')"
#define MOV(prod, tipo, devol, cant, fecha, motivo, equipo, mant)                              \
    "INSERT INTO movimientos (producto_id, tipo, es_devolucion, cantidad_milesimas, fecha, "  \
    "motivo, equipo_id, mantenimiento_id) VALUES (" PR(prod) ", '" tipo "', " devol ", " cant \
    ", '" fecha "', '" motivo "', " equipo ", " mant ");"

/* Las cantidades van en milesimas (20000 = 20 piezas, 3250 = 3.25 m). */
static const char DEMO_SQL[] =
    "INSERT INTO equipos (nombre, tipo, marca, modelo, numero_serie, ubicacion, "
    "fecha_adquisicion, estado, observaciones) VALUES "
    "('Cobot UR3e', 'Cobot', 'Universal Robots', 'UR3e', 'DEMO-EQ-01', 'Laboratorio A', "
    "'2024-03-15', 'Operativo', 'Brazo colaborativo para prácticas'), "
    "('Robot ABB IRB 120', 'Robot', 'ABB', 'IRB 120', 'DEMO-EQ-02', 'Laboratorio A', "
    "'2023-08-20', 'En mantenimiento', NULL), "
    "('PLC Siemens S7-1200', 'PLC', 'Siemens', 'S7-1200', 'DEMO-EQ-03', 'Laboratorio B', "
    "'2022-11-05', 'Operativo', NULL), "
    "('Impresora 3D Prusa MK4', 'Impresora 3D', 'Prusa Research', 'MK4', 'DEMO-EQ-04', "
    "'Taller', '2025-01-10', 'Operativo', NULL), "
    "('Mesa de pruebas neumática', 'Otro', NULL, NULL, 'DEMO-EQ-05', 'Taller', NULL, "
    "'Fuera de servicio', 'Pendiente de repuestos');"

    "INSERT INTO productos (codigo, nombre, categoria, descripcion, unidad, "
    "stock_minimo_milesimas, ubicacion) VALUES "
    "('DEMO-SEN-001', 'Sensor ultrasónico HC-SR04', 'Sensor', 'Medición de distancia', "
    "'Pieza', 5000, 'Estante A'), "
    "('DEMO-SEN-002', 'Sensor infrarrojo', 'Sensor', NULL, 'Pieza', 5000, 'Estante A'), "
    "('DEMO-MCU-001', 'Arduino Uno R3', 'Microcontrolador', NULL, 'Pieza', 3000, 'Estante B'), "
    "('DEMO-MOT-001', 'Motor DC 12 V', 'Motor', NULL, 'Pieza', 4000, 'Estante B'), "
    "('DEMO-RES-001', 'Resistencia 220 ohm', 'Resistencia', NULL, 'Pieza', 50000, 'Cajón 1'), "
    "('DEMO-CAB-001', 'Cable dupont', 'Cable', 'Macho-hembra', 'Metro', 2500, 'Cajón 2'), "
    "('DEMO-FIL-001', 'Filamento PLA 1.75 mm', 'Otro', 'Para impresión 3D', 'Kilogramo', "
    "1000, 'Taller');"

    "INSERT INTO mantenimientos (equipo_id, fecha, tipo, descripcion, observaciones, tecnico) "
    "VALUES "
    "(" EQ("01") ", '2026-10-15', 'Preventivo', "
    "'Revisión general y lubricación de articulaciones', NULL, 'Luis Pérez'), "
    "(" EQ("02") ", '2026-11-20', 'Correctivo', 'Reemplazo del motor del eje 2', "
    "'Pieza importada', 'María Gómez'), "
    "(" EQ("03") ", '2026-09-30', 'Preventivo', "
    "'Actualización de firmware y respaldo del programa', NULL, 'Luis Pérez'), "
    "(" EQ("04") ", '2026-11-05', 'Preventivo', "
    "'Limpieza de la boquilla y calibración de la cama', NULL, NULL);"

    /* Existencias iniciales */
    MOV("SEN-001", "Entrada", "0", "20000",  "2026-09-01", "Existencia inicial", "NULL", "NULL")
    MOV("SEN-002", "Entrada", "0", "3000",   "2026-09-01", "Existencia inicial", "NULL", "NULL")
    MOV("MCU-001", "Entrada", "0", "8000",   "2026-09-01", "Existencia inicial", "NULL", "NULL")
    MOV("MOT-001", "Entrada", "0", "10000",  "2026-09-01", "Existencia inicial", "NULL", "NULL")
    MOV("RES-001", "Entrada", "0", "200000", "2026-09-01", "Existencia inicial", "NULL", "NULL")
    MOV("CAB-001", "Entrada", "0", "15500",  "2026-09-01", "Existencia inicial", "NULL", "NULL")
    MOV("FIL-001", "Entrada", "0", "4500",   "2026-09-01", "Existencia inicial", "NULL", "NULL")
    /* Compras, usos y una devolucion */
    MOV("RES-001", "Entrada", "0", "100000", "2026-10-01", "Compra de resistencias", "NULL", "NULL")
    MOV("SEN-001", "Salida",  "0", "4000",   "2026-10-10", "Práctica de laboratorio de sensores", "NULL", "NULL")
    MOV("CAB-001", "Salida",  "0", "3250",   "2026-10-25", "Cableado del tablero de pruebas", EQ("03"), "NULL")
    MOV("FIL-001", "Salida",  "0", "500",    "2026-11-05", "Impresión de piezas de prueba", EQ("04"), MT("04", "2026-11-05"))
    MOV("MCU-001", "Salida",  "0", "6000",   "2026-11-12", "Proyecto de robótica móvil", "NULL", "NULL")
    MOV("MOT-001", "Salida",  "0", "2000",   "2026-11-20", "Reemplazo de motor del eje 2", EQ("02"), MT("02", "2026-11-20"))
    MOV("MOT-001", "Entrada", "1", "1000",   "2026-11-22", "Devolución de motor sobrante", EQ("02"), MT("02", "2026-11-20"));

/* Ya estan cargados si existe algun equipo de demostracion. Devuelve 1, 0 o -1 si hay error. */
static int ya_cargados(sqlite3 *db) {
    sqlite3_stmt *st = NULL;
    int resultado = -1;

    if (sqlite3_prepare_v2(db, "SELECT COUNT(*) FROM equipos WHERE numero_serie LIKE 'DEMO-%';",
                           -1, &st, NULL) != SQLITE_OK) {
        fprintf(stderr, "Error al preparar la consulta: %s\n", sqlite3_errmsg(db));
        return -1;
    }
    if (sqlite3_step(st) == SQLITE_ROW) {
        resultado = sqlite3_column_int(st, 0) > 0;
    } else {
        fprintf(stderr, "Error al comprobar los datos de demostración: %s\n", sqlite3_errmsg(db));
    }
    sqlite3_finalize(st);
    return resultado;
}

void demo_cargar(sqlite3 *db) {
    char *mensaje = NULL;
    int cargados;

    printf("\n--- Datos de demostración ---\n");
    cargados = ya_cargados(db);
    if (cargados < 0) return;
    if (cargados == 1) {
        printf("Los datos de demostración ya están cargados. No se agregó nada.\n");
        return;
    }

    printf("Se cargarán 5 equipos, 7 productos, 4 mantenimientos y 14 movimientos de ejemplo.\n"
           "Sus series y códigos empiezan con DEMO-.\n");
    if (!utils_confirmar("¿Cargar los datos de demostración? (S/N): ")) {
        printf("Operación cancelada.\n");
        return;
    }

    /* Todo o nada: si algo falla se deshace por completo. */
    if (sqlite3_exec(db, "BEGIN;", NULL, NULL, &mensaje) != SQLITE_OK) {
        fprintf(stderr, "Error de la base de datos: %s\n", mensaje);
        sqlite3_free(mensaje);
        return;
    }
    if (sqlite3_exec(db, DEMO_SQL, NULL, NULL, &mensaje) != SQLITE_OK) {
        fprintf(stderr, "No se pudieron cargar los datos de demostración: %s\n", mensaje);
        sqlite3_free(mensaje);
        sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL);
        printf("No se cargó nada.\n");
        return;
    }
    if (sqlite3_exec(db, "COMMIT;", NULL, NULL, &mensaje) != SQLITE_OK) {
        fprintf(stderr, "Error al guardar: %s\n", mensaje);
        sqlite3_free(mensaje);
        sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL);
        printf("No se cargó nada.\n");
        return;
    }
    printf("Datos de demostración cargados correctamente.\n");
}
