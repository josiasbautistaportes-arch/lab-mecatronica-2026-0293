#include <stdio.h>
#include <string.h>
#include "mantenimiento.h"
#include "utils.h"

#define ID_MAXIMO 2147483647L

static const char *const TIPOS[] = {"Preventivo", "Correctivo"};

/* ---------- utilidades internas ---------- */

static sqlite3_stmt *preparar(sqlite3 *db, const char *sql) {
    sqlite3_stmt *st = NULL;

    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        fprintf(stderr, "Error al preparar la consulta: %s\n", sqlite3_errmsg(db));
        return NULL;
    }
    return st;
}

/* Texto vacio -> NULL en la base; si no, el texto. */
static void bind_texto(sqlite3_stmt *st, int pos, const char *texto) {
    if (texto[0] == '\0') {
        sqlite3_bind_null(st, pos);
    } else {
        sqlite3_bind_text(st, pos, texto, -1, SQLITE_TRANSIENT);
    }
}

/* Texto de una columna; cadena vacia si es NULL. Valido hasta el siguiente sqlite3_step. */
static const char *texto_col(sqlite3_stmt *st, int col) {
    const unsigned char *t = sqlite3_column_text(st, col);

    return t != NULL ? (const char *)t : "";
}

/*
 * Muestra los equipos registrados y pide el ID de uno.
 * Devuelve 1 si se eligio un equipo que existe (guarda su nombre), 0 si no.
 */
static int elegir_equipo(sqlite3 *db, long *id, char *nombre, size_t n) {
    sqlite3_stmt *st = preparar(db, "SELECT id, nombre, estado FROM equipos ORDER BY id;");
    int rc;
    int filas = 0;

    if (st == NULL) {
        return 0;
    }
    printf("\nEquipos registrados:\n");
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        printf("  %-5d %s (%s)\n", sqlite3_column_int(st, 0), texto_col(st, 1), texto_col(st, 2));
        filas++;
    }
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al leer los equipos: %s\n", sqlite3_errmsg(db));
        sqlite3_finalize(st);
        return 0;
    }
    sqlite3_finalize(st);

    if (filas == 0) {
        printf("No hay equipos registrados. Registra uno primero en el módulo de equipos.\n");
        return 0;
    }
    if (!utils_leer_entero("\nID del equipo (0 = cancelar): ", 0, ID_MAXIMO, id) || *id == 0) {
        return 0;
    }

    st = preparar(db, "SELECT nombre FROM equipos WHERE id = ?;");
    if (st == NULL) {
        return 0;
    }
    sqlite3_bind_int(st, 1, (int)*id);
    rc = sqlite3_step(st);
    if (rc == SQLITE_ROW) {
        snprintf(nombre, n, "%s", texto_col(st, 0));
    } else if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al buscar el equipo: %s\n", sqlite3_errmsg(db));
    }
    sqlite3_finalize(st);

    if (rc == SQLITE_DONE) {
        printf("No existe un equipo con ID %ld.\n", *id);
    }
    return rc == SQLITE_ROW;
}

/* ---------- opciones del menu ---------- */

static void registrar(sqlite3 *db) {
    long equipo_id;
    long tipo;
    char nombre[101];
    char fecha[11];
    char descripcion[301];
    char observaciones[301];
    char tecnico[101];
    sqlite3_stmt *st;

    printf("\n--- Registrar mantenimiento ---\n");
    if (!elegir_equipo(db, &equipo_id, nombre, sizeof nombre)) return;
    printf("Equipo seleccionado: %s\n", nombre);

    if (!utils_leer_fecha("Fecha del mantenimiento DD/MM/AAAA (Enter = hoy): ",
                          FECHA_HOY_DEFECTO | FECHA_NO_FUTURA, fecha, sizeof fecha)) return;

    printf("Tipo de mantenimiento:\n  1) Preventivo\n  2) Correctivo\n");
    if (!utils_leer_entero("Opción: ", 1, 2, &tipo)) return;

    if (!utils_leer_texto("Descripción del trabajo realizado: ",
                          descripcion, sizeof descripcion, 1)) return;
    if (!utils_leer_texto("Observaciones (opcional): ",
                          observaciones, sizeof observaciones, 0)) return;
    if (!utils_leer_texto("Técnico responsable (opcional): ",
                          tecnico, sizeof tecnico, 0)) return;

    st = preparar(db,
        "INSERT INTO mantenimientos (equipo_id, fecha, tipo, descripcion, observaciones, tecnico) "
        "VALUES (?, ?, ?, ?, ?, ?);");
    if (st == NULL) return;
    sqlite3_bind_int(st, 1, (int)equipo_id);
    sqlite3_bind_text(st, 2, fecha, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 3, TIPOS[tipo - 1], -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 4, descripcion, -1, SQLITE_TRANSIENT);
    bind_texto(st, 5, observaciones);
    bind_texto(st, 6, tecnico);

    if (sqlite3_step(st) == SQLITE_DONE) {
        printf("Mantenimiento registrado con ID %lld para el equipo \"%s\".\n",
               (long long)sqlite3_last_insert_rowid(db), nombre);
        printf("Recuerda: el estado del equipo no cambia solo. Si corresponde, "
               "cámbialo en Equipos > Cambiar estado.\n");
    } else {
        fprintf(stderr, "Error de la base de datos: %s\n", sqlite3_errmsg(db));
    }
    sqlite3_finalize(st);
}

static void historial(sqlite3 *db) {
    long equipo_id;
    char nombre[101];
    sqlite3_stmt *st;
    int rc;
    int filas = 0;

    printf("\n--- Historial de mantenimiento de un equipo ---\n");
    if (!elegir_equipo(db, &equipo_id, nombre, sizeof nombre)) return;

    st = preparar(db,
        "SELECT id, fecha, tipo, descripcion, observaciones, tecnico "
        "FROM mantenimientos WHERE equipo_id = ? ORDER BY fecha DESC, id DESC;");
    if (st == NULL) return;
    sqlite3_bind_int(st, 1, (int)equipo_id);

    printf("\nHistorial de \"%s\":\n", nombre);
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        char fecha[16];

        utils_fecha_para_mostrar(texto_col(st, 1), fecha, sizeof fecha);
        printf("\n  #%d  %s  %s\n", sqlite3_column_int(st, 0), fecha, texto_col(st, 2));
        printf("      Trabajo realizado: %s\n", texto_col(st, 3));
        if (texto_col(st, 4)[0] != '\0') {
            printf("      Observaciones:     %s\n", texto_col(st, 4));
        }
        if (texto_col(st, 5)[0] != '\0') {
            printf("      Técnico:           %s\n", texto_col(st, 5));
        }
        filas++;
    }
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al leer el historial: %s\n", sqlite3_errmsg(db));
    } else if (filas == 0) {
        printf("Este equipo no tiene mantenimientos registrados.\n");
    } else {
        printf("\nTotal: %d mantenimiento(s).\n", filas);
    }
    sqlite3_finalize(st);
}

static void listar_todos(sqlite3 *db) {
    sqlite3_stmt *st = preparar(db,
        "SELECT m.id, m.fecha, e.nombre, m.tipo, m.descripcion "
        "FROM mantenimientos m JOIN equipos e ON e.id = m.equipo_id "
        "ORDER BY m.fecha DESC, m.id DESC;");
    int rc;
    int filas = 0;

    if (st == NULL) return;

    printf("\n%-5s %-11s %-24s %-11s %s\n", "ID", "FECHA", "EQUIPO", "TIPO", "TRABAJO REALIZADO");
    printf("----- ----------- ------------------------ ----------- -----------------\n");
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        char fecha[16];

        utils_fecha_para_mostrar(texto_col(st, 1), fecha, sizeof fecha);
        printf("%-5d %-11s %-24s %-11s %s\n", sqlite3_column_int(st, 0), fecha,
               texto_col(st, 2), texto_col(st, 3), texto_col(st, 4));
        filas++;
    }
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al leer los mantenimientos: %s\n", sqlite3_errmsg(db));
    } else if (filas == 0) {
        printf("No hay mantenimientos registrados.\n");
    }
    sqlite3_finalize(st);
}

void mantenimiento_menu(sqlite3 *db) {
    long opcion;

    do {
        printf("\n===== MANTENIMIENTO =====\n"
               "1) Registrar mantenimiento\n"
               "2) Historial de un equipo\n"
               "3) Listar todos los mantenimientos\n"
               "0) Volver al menú principal\n");
        if (!utils_leer_entero("Opción: ", 0, 3, &opcion)) {
            return;   /* se acabó la entrada */
        }
        switch (opcion) {
            case 1: registrar(db);   break;
            case 2: historial(db);   break;
            case 3: listar_todos(db); break;
            default: break;
        }
    } while (opcion != 0);
}
