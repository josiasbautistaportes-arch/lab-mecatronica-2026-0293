#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "equipos.h"
#include "utils.h"

#define ID_MAXIMO 2147483647L

/* Listas fijas: deben coincidir con los CHECK de la tabla equipos. */
static const char *const TIPOS[]   = {"Robot", "Cobot", "PLC", "Impresora 3D", "Otro"};
static const char *const ESTADOS[] = {"Operativo", "En mantenimiento", "Fuera de servicio"};
#define N_TIPOS   ((int)(sizeof TIPOS / sizeof TIPOS[0]))
#define N_ESTADOS ((int)(sizeof ESTADOS / sizeof ESTADOS[0]))

/* Un equipo en memoria. Texto vacio = dato sin valor (NULL en la base). */
typedef struct {
    long id;
    char nombre[101];
    int  tipo;               /* posicion en TIPOS (-1 = sin elegir)   */
    char marca[61];
    char modelo[61];
    char serie[61];
    char ubicacion[101];
    char fecha_adq[11];      /* AAAA-MM-DD o vacia                    */
    int  estado;             /* posicion en ESTADOS (-1 = sin elegir) */
    char observaciones[201];
    char actualizado[20];    /* AAAA-MM-DD HH:MM:SS                   */
} Equipo;

/* ---------- utilidades internas ---------- */

static sqlite3_stmt *preparar(sqlite3 *db, const char *sql) {
    sqlite3_stmt *st = NULL;

    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        fprintf(stderr, "Error al preparar la consulta: %s\n", sqlite3_errmsg(db));
        return NULL;
    }
    return st;
}

static void mostrar_error_db(sqlite3 *db) {
    if (sqlite3_extended_errcode(db) == SQLITE_CONSTRAINT_UNIQUE) {
        printf("Error: ya existe un equipo con ese número de serie.\n");
    } else {
        fprintf(stderr, "Error de la base de datos: %s\n", sqlite3_errmsg(db));
    }
}

/* Texto vacio -> NULL en la base; si no, el texto (SQLite guarda su propia copia). */
static void bind_texto(sqlite3_stmt *st, int pos, const char *texto) {
    if (texto[0] == '\0') {
        sqlite3_bind_null(st, pos);
    } else {
        sqlite3_bind_text(st, pos, texto, -1, SQLITE_TRANSIENT);
    }
}

/* Copia una columna de texto al buffer; si es NULL deja cadena vacia. */
static void copiar_columna(char *destino, size_t n, sqlite3_stmt *st, int col) {
    const unsigned char *t = sqlite3_column_text(st, col);

    snprintf(destino, n, "%s", t != NULL ? (const char *)t : "");
}

static const char *o_guion(const char *texto) {
    return texto[0] != '\0' ? texto : "-";
}

static int indice_en_lista(const char *texto, const char *const lista[], int n) {
    for (int i = 0; i < n; i++) {
        if (strcmp(texto, lista[i]) == 0) {
            return i;
        }
    }
    return -1;
}

/*
 * Muestra una lista numerada y pide elegir una opcion.
 * Si 'actual' >= 0, Enter conserva esa opcion. Devuelve el indice elegido
 * (0..n-1) o -1 si se acabo la entrada.
 */
static int elegir_de_lista(const char *titulo, const char *const lista[], int n, int actual) {
    char buf[16];

    for (;;) {
        char *fin = NULL;
        long v;

        printf("%s\n", titulo);
        for (int i = 0; i < n; i++) {
            printf("  %d) %s\n", i + 1, lista[i]);
        }
        if (!utils_leer_linea(actual >= 0 ? "Opción (Enter = mantener): " : "Opción: ",
                              buf, sizeof buf)) {
            return -1;
        }
        if (buf[0] == '\0' && actual >= 0) {
            return actual;
        }
        v = strtol(buf, &fin, 10);
        if (buf[0] != '\0' && *fin == '\0' && v >= 1 && v <= n) {
            return (int)v - 1;
        }
        printf("Opción no válida.\n");
    }
}

/*
 * Pide un dato de texto. Al registrar, se escribe directamente.
 * Al editar se muestra el valor actual: Enter lo conserva y "-" lo borra (si es opcional).
 * Devuelve 0 si se acabo la entrada.
 */
static int pedir_campo(const char *etiqueta, char *valor, size_t n, int obligatorio, int edicion) {
    char prompt[256];
    char buf[256];

    if (!edicion) {
        snprintf(prompt, sizeof prompt, "%s%s: ", etiqueta, obligatorio ? "" : " (opcional)");
        if (!utils_leer_texto(prompt, buf, n < sizeof buf ? n : sizeof buf, obligatorio)) {
            return 0;
        }
        snprintf(valor, n, "%s", buf);
        return 1;
    }

    snprintf(prompt, sizeof prompt, "%s [%s]: ", etiqueta, o_guion(valor));
    for (;;) {
        if (!utils_leer_linea(prompt, buf, n < sizeof buf ? n : sizeof buf)) {
            return 0;
        }
        if (buf[0] == '\0') {
            return 1;                      /* conservar */
        }
        if (strcmp(buf, "-") == 0) {
            if (obligatorio) {
                printf("Este dato es obligatorio: no se puede borrar.\n");
                continue;
            }
            valor[0] = '\0';
            return 1;
        }
        snprintf(valor, n, "%s", buf);
        return 1;
    }
}

/* Pide todos los datos del equipo (registro o edicion). Devuelve 0 si se cancela. */
static int pedir_equipo(Equipo *e, int edicion) {
    int r;

    if (!pedir_campo("Nombre", e->nombre, sizeof e->nombre, 1, edicion)) return 0;

    r = elegir_de_lista("Tipo de equipo:", TIPOS, N_TIPOS, edicion ? e->tipo : -1);
    if (r < 0) return 0;
    e->tipo = r;

    if (!pedir_campo("Marca", e->marca, sizeof e->marca, 0, edicion)) return 0;
    if (!pedir_campo("Modelo", e->modelo, sizeof e->modelo, 0, edicion)) return 0;
    if (!pedir_campo("Número de serie", e->serie, sizeof e->serie, 0, edicion)) return 0;
    if (!pedir_campo("Ubicación", e->ubicacion, sizeof e->ubicacion, 0, edicion)) return 0;

    if (!edicion) {
        if (!utils_leer_fecha("Fecha de adquisición DD/MM/AAAA (Enter = desconocida): ",
                              FECHA_OPCIONAL, e->fecha_adq, sizeof e->fecha_adq)) return 0;
    } else {
        char mostrar[16];

        utils_fecha_para_mostrar(e->fecha_adq, mostrar, sizeof mostrar);
        printf("Fecha de adquisición actual: %s\n", mostrar);
        if (utils_confirmar("¿Cambiarla? (S/N): ")) {
            if (!utils_leer_fecha("Nueva fecha DD/MM/AAAA (Enter = desconocida): ",
                                  FECHA_OPCIONAL, e->fecha_adq, sizeof e->fecha_adq)) return 0;
        }
    }

    r = elegir_de_lista("Estado:", ESTADOS, N_ESTADOS, edicion ? e->estado : -1);
    if (r < 0) return 0;
    e->estado = r;

    return pedir_campo("Observaciones", e->observaciones, sizeof e->observaciones, 0, edicion);
}

/* Enlaza los 9 datos del equipo en el orden: nombre, tipo, marca, modelo, serie,
   ubicacion, fecha de adquisicion, estado, observaciones. */
static void bind_equipo(sqlite3_stmt *st, const Equipo *e) {
    sqlite3_bind_text(st, 1, e->nombre, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, TIPOS[e->tipo], -1, SQLITE_TRANSIENT);
    bind_texto(st, 3, e->marca);
    bind_texto(st, 4, e->modelo);
    bind_texto(st, 5, e->serie);
    bind_texto(st, 6, e->ubicacion);
    bind_texto(st, 7, e->fecha_adq);
    sqlite3_bind_text(st, 8, ESTADOS[e->estado], -1, SQLITE_TRANSIENT);
    bind_texto(st, 9, e->observaciones);
}

/* Busca un equipo por id. Devuelve 1 si existe, 0 si no existe, -1 si hubo error. */
static int cargar_equipo(sqlite3 *db, long id, Equipo *e) {
    sqlite3_stmt *st = preparar(db,
        "SELECT id, nombre, tipo, marca, modelo, numero_serie, ubicacion, "
        "fecha_adquisicion, estado, observaciones, fecha_actualizacion "
        "FROM equipos WHERE id = ?;");
    int rc, resultado = 0;
    char texto[32];

    if (st == NULL) return -1;
    sqlite3_bind_int(st, 1, (int)id);

    rc = sqlite3_step(st);
    if (rc == SQLITE_ROW) {
        memset(e, 0, sizeof *e);
        e->id = sqlite3_column_int(st, 0);
        copiar_columna(e->nombre, sizeof e->nombre, st, 1);
        copiar_columna(texto, sizeof texto, st, 2);
        e->tipo = indice_en_lista(texto, TIPOS, N_TIPOS);
        copiar_columna(e->marca, sizeof e->marca, st, 3);
        copiar_columna(e->modelo, sizeof e->modelo, st, 4);
        copiar_columna(e->serie, sizeof e->serie, st, 5);
        copiar_columna(e->ubicacion, sizeof e->ubicacion, st, 6);
        copiar_columna(e->fecha_adq, sizeof e->fecha_adq, st, 7);
        copiar_columna(texto, sizeof texto, st, 8);
        e->estado = indice_en_lista(texto, ESTADOS, N_ESTADOS);
        copiar_columna(e->observaciones, sizeof e->observaciones, st, 9);
        copiar_columna(e->actualizado, sizeof e->actualizado, st, 10);
        resultado = 1;
    } else if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al leer el equipo: %s\n", sqlite3_errmsg(db));
        resultado = -1;
    }
    sqlite3_finalize(st);
    return resultado;
}

static void imprimir_detalle(const Equipo *e) {
    char fecha[16];
    char actualizado[32];

    utils_fecha_para_mostrar(e->fecha_adq, fecha, sizeof fecha);
    utils_fecha_para_mostrar(e->actualizado, actualizado, sizeof actualizado);
    printf("  ID:                    %ld\n", e->id);
    printf("  Nombre:                %s\n", e->nombre);
    printf("  Tipo:                  %s\n", e->tipo >= 0 ? TIPOS[e->tipo] : "-");
    printf("  Marca:                 %s\n", o_guion(e->marca));
    printf("  Modelo:                %s\n", o_guion(e->modelo));
    printf("  Número de serie:       %s\n", o_guion(e->serie));
    printf("  Ubicación:             %s\n", o_guion(e->ubicacion));
    printf("  Fecha de adquisición:  %s\n", fecha);
    printf("  Estado:                %s\n", e->estado >= 0 ? ESTADOS[e->estado] : "-");
    printf("  Observaciones:         %s\n", o_guion(e->observaciones));
    printf("  Última actualización:  %s%s%s\n", actualizado,
           strlen(e->actualizado) > 11 ? " " : "",
           strlen(e->actualizado) > 11 ? e->actualizado + 11 : "");
}

/* Pide un ID (0 = cancelar). Devuelve 1 si se obtuvo un ID, 0 si se cancela. */
static int pedir_id(const char *mensaje, long *id) {
    if (!utils_leer_entero(mensaje, 0, ID_MAXIMO, id) || *id == 0) {
        return 0;
    }
    return 1;
}

/* Recorre el resultado de una consulta de 5 columnas e imprime una tabla. */
static void imprimir_tabla(sqlite3 *db, sqlite3_stmt *st, const char *si_vacio) {
    int filas = 0;
    int rc;

    printf("\n%-5s %-24s %-13s %-18s %-20s\n", "ID", "NOMBRE", "TIPO", "ESTADO", "UBICACIÓN");
    printf("----- ------------------------ ------------- ------------------ --------------------\n");
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        char ubicacion[101];

        copiar_columna(ubicacion, sizeof ubicacion, st, 4);
        printf("%-5d %-24s %-13s %-18s %-20s\n",
               sqlite3_column_int(st, 0),
               (const char *)sqlite3_column_text(st, 1),
               (const char *)sqlite3_column_text(st, 2),
               (const char *)sqlite3_column_text(st, 3),
               o_guion(ubicacion));
        filas++;
    }
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al leer los equipos: %s\n", sqlite3_errmsg(db));
        return;
    }
    if (filas == 0) {
        printf("%s\n", si_vacio);
    }
}

/* ---------- opciones del menu ---------- */

static void registrar(sqlite3 *db) {
    Equipo e;
    sqlite3_stmt *st;

    memset(&e, 0, sizeof e);
    e.tipo = -1;
    e.estado = -1;

    printf("\n--- Registrar equipo ---\n");
    if (!pedir_equipo(&e, 0)) return;

    st = preparar(db,
        "INSERT INTO equipos (nombre, tipo, marca, modelo, numero_serie, ubicacion, "
        "fecha_adquisicion, estado, observaciones) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?);");
    if (st == NULL) return;
    bind_equipo(st, &e);

    if (sqlite3_step(st) == SQLITE_DONE) {
        printf("Equipo registrado con ID %lld.\n", (long long)sqlite3_last_insert_rowid(db));
    } else {
        mostrar_error_db(db);
    }
    sqlite3_finalize(st);
}

static void listar(sqlite3 *db) {
    sqlite3_stmt *st = preparar(db,
        "SELECT id, nombre, tipo, estado, ubicacion FROM equipos ORDER BY id;");

    if (st == NULL) return;
    imprimir_tabla(db, st, "No hay equipos registrados.");
    sqlite3_finalize(st);
}

static void buscar(sqlite3 *db) {
    char texto[101];
    sqlite3_stmt *st;

    printf("\n--- Buscar equipos por nombre ---\n");
    if (!utils_leer_texto("Nombre (o parte del nombre): ", texto, sizeof texto, 1)) return;

    st = preparar(db,
        "SELECT id, nombre, tipo, estado, ubicacion FROM equipos "
        "WHERE instr(lower(nombre), lower(?)) > 0 ORDER BY nombre;");
    if (st == NULL) return;
    sqlite3_bind_text(st, 1, texto, -1, SQLITE_TRANSIENT);
    imprimir_tabla(db, st, "No se encontraron equipos con ese nombre.");
    sqlite3_finalize(st);
}

static void detalle(sqlite3 *db) {
    long id;
    Equipo e;
    int r;

    printf("\n--- Detalle de un equipo ---\n");
    if (!pedir_id("ID del equipo (0 = cancelar): ", &id)) return;

    r = cargar_equipo(db, id, &e);
    if (r == 0) {
        printf("No existe un equipo con ID %ld.\n", id);
    } else if (r > 0) {
        printf("\n");
        imprimir_detalle(&e);
    }
}

static void actualizar(sqlite3 *db) {
    long id;
    Equipo e;
    sqlite3_stmt *st;
    int r;

    printf("\n--- Actualizar equipo ---\n");
    if (!pedir_id("ID del equipo (0 = cancelar): ", &id)) return;

    r = cargar_equipo(db, id, &e);
    if (r == 0) {
        printf("No existe un equipo con ID %ld.\n", id);
        return;
    }
    if (r < 0) return;

    printf("\nDatos actuales:\n");
    imprimir_detalle(&e);
    printf("\nEnter = mantener el valor actual. Escribe - para borrar un dato opcional.\n");
    if (!pedir_equipo(&e, 1)) return;

    st = preparar(db,
        "UPDATE equipos SET nombre = ?, tipo = ?, marca = ?, modelo = ?, numero_serie = ?, "
        "ubicacion = ?, fecha_adquisicion = ?, estado = ?, observaciones = ?, "
        "fecha_actualizacion = datetime('now','localtime') WHERE id = ?;");
    if (st == NULL) return;
    bind_equipo(st, &e);
    sqlite3_bind_int(st, 10, (int)id);

    if (sqlite3_step(st) == SQLITE_DONE) {
        printf("Equipo %ld actualizado.\n", id);
    } else {
        mostrar_error_db(db);
    }
    sqlite3_finalize(st);
}

static void cambiar_estado(sqlite3 *db) {
    long id;
    Equipo e;
    sqlite3_stmt *st;
    int r, nuevo;

    printf("\n--- Cambiar estado de un equipo ---\n");
    if (!pedir_id("ID del equipo (0 = cancelar): ", &id)) return;

    r = cargar_equipo(db, id, &e);
    if (r == 0) {
        printf("No existe un equipo con ID %ld.\n", id);
        return;
    }
    if (r < 0) return;

    printf("Equipo: %s. Estado actual: %s\n", e.nombre, e.estado >= 0 ? ESTADOS[e.estado] : "-");
    nuevo = elegir_de_lista("Nuevo estado:", ESTADOS, N_ESTADOS, -1);
    if (nuevo < 0) return;
    if (nuevo == e.estado) {
        printf("El equipo ya tiene ese estado. No se hicieron cambios.\n");
        return;
    }

    st = preparar(db,
        "UPDATE equipos SET estado = ?, fecha_actualizacion = datetime('now','localtime') "
        "WHERE id = ?;");
    if (st == NULL) return;
    sqlite3_bind_text(st, 1, ESTADOS[nuevo], -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(st, 2, (int)id);

    if (sqlite3_step(st) == SQLITE_DONE) {
        printf("Estado actualizado: %s.\n", ESTADOS[nuevo]);
    } else {
        mostrar_error_db(db);
    }
    sqlite3_finalize(st);
}

static void eliminar(sqlite3 *db) {
    long id;
    Equipo e;
    sqlite3_stmt *st;
    int r, rc, mantenimientos = 0, movimientos = 0;
    char pregunta[200];

    printf("\n--- Eliminar equipo ---\n");
    if (!pedir_id("ID del equipo (0 = cancelar): ", &id)) return;

    r = cargar_equipo(db, id, &e);
    if (r == 0) {
        printf("No existe un equipo con ID %ld.\n", id);
        return;
    }
    if (r < 0) return;

    /* El mismo parametro ?1 se usa dos veces: solo hay que enlazarlo una vez. */
    st = preparar(db,
        "SELECT (SELECT COUNT(*) FROM mantenimientos WHERE equipo_id = ?1), "
        "       (SELECT COUNT(*) FROM movimientos    WHERE equipo_id = ?1);");
    if (st == NULL) return;
    sqlite3_bind_int(st, 1, (int)id);
    rc = sqlite3_step(st);
    if (rc == SQLITE_ROW) {
        mantenimientos = sqlite3_column_int(st, 0);
        movimientos = sqlite3_column_int(st, 1);
    }
    sqlite3_finalize(st);
    if (rc != SQLITE_ROW) {
        fprintf(stderr, "Error al comprobar los registros asociados: %s\n", sqlite3_errmsg(db));
        return;
    }

    if (mantenimientos > 0 || movimientos > 0) {
        printf("No se puede eliminar el equipo \"%s\": tiene %d mantenimiento(s) y "
               "%d movimiento(s) de inventario asociados.\n"
               "Se conservan para no perder el historial. Si ya no se usa, "
               "cambia su estado a \"Fuera de servicio\".\n",
               e.nombre, mantenimientos, movimientos);
        return;
    }

    snprintf(pregunta, sizeof pregunta, "¿Eliminar el equipo \"%s\" (ID %ld)? (S/N): ", e.nombre, id);
    if (!utils_confirmar(pregunta)) {
        printf("Operación cancelada.\n");
        return;
    }

    st = preparar(db, "DELETE FROM equipos WHERE id = ?;");
    if (st == NULL) return;
    sqlite3_bind_int(st, 1, (int)id);
    if (sqlite3_step(st) == SQLITE_DONE) {
        printf("Equipo eliminado.\n");
    } else {
        mostrar_error_db(db);
    }
    sqlite3_finalize(st);
}

void equipos_menu(sqlite3 *db) {
    long opcion;

    do {
        printf("\n===== EQUIPOS =====\n"
               "1) Registrar equipo\n"
               "2) Listar equipos\n"
               "3) Buscar por nombre\n"
               "4) Ver detalle de un equipo\n"
               "5) Actualizar equipo\n"
               "6) Cambiar estado\n"
               "7) Eliminar equipo\n"
               "0) Volver al menú principal\n");
        if (!utils_leer_entero("Opción: ", 0, 7, &opcion)) {
            return;   /* se acabó la entrada */
        }
        switch (opcion) {
            case 1: registrar(db);      break;
            case 2: listar(db);         break;
            case 3: buscar(db);         break;
            case 4: detalle(db);        break;
            case 5: actualizar(db);     break;
            case 6: cambiar_estado(db); break;
            case 7: eliminar(db);       break;
            default: break;
        }
    } while (opcion != 0);
}
