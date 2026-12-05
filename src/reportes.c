#include <stdio.h>
#include <string.h>
#include "reportes.h"
#include "utils.h"

#define ID_MAXIMO 2147483647L

/* ---------- utilidades internas ---------- */

static sqlite3_stmt *preparar(sqlite3 *db, const char *sql) {
    sqlite3_stmt *st = NULL;

    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        fprintf(stderr, "Error al preparar la consulta: %s\n", sqlite3_errmsg(db));
        return NULL;
    }
    return st;
}

static const char *texto_col(sqlite3_stmt *st, int col) {
    const unsigned char *t = sqlite3_column_text(st, col);

    return t != NULL ? (const char *)t : "";
}

static const char *o_guion(const char *texto) {
    return texto[0] != '\0' ? texto : "-";
}

/* Comprueba si existe una fila con ese id. Devuelve 1 si existe, 0 si no, -1 si hay error. */
static int existe(sqlite3 *db, const char *sql, long id) {
    sqlite3_stmt *st = preparar(db, sql);
    int resultado = -1;

    if (st == NULL) return -1;
    sqlite3_bind_int(st, 1, (int)id);
    if (sqlite3_step(st) == SQLITE_ROW) {
        resultado = sqlite3_column_int(st, 0) > 0;
    } else {
        fprintf(stderr, "Error al comprobar el registro: %s\n", sqlite3_errmsg(db));
    }
    sqlite3_finalize(st);
    return resultado;
}

/* Muestra los productos y pide un ID (0 = todos). Devuelve 0 si se cancela o no existe. */
static int pedir_producto_o_todos(sqlite3 *db, long *id) {
    sqlite3_stmt *st = preparar(db, "SELECT id, codigo, nombre FROM productos ORDER BY nombre;");
    int rc;
    int filas = 0;

    if (st == NULL) return 0;
    printf("\nProductos:\n");
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        printf("  %-5d %-14s %s\n", sqlite3_column_int(st, 0), texto_col(st, 1), texto_col(st, 2));
        filas++;
    }
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al leer los productos: %s\n", sqlite3_errmsg(db));
        sqlite3_finalize(st);
        return 0;
    }
    sqlite3_finalize(st);
    if (filas == 0) {
        printf("No hay productos registrados.\n");
        return 0;
    }
    if (!utils_leer_entero("\nID del producto (0 = todos): ", 0, ID_MAXIMO, id)) return 0;
    if (*id > 0) {
        int r = existe(db, "SELECT COUNT(*) FROM productos WHERE id = ?;", *id);

        if (r == 0) printf("No existe un producto con ID %ld.\n", *id);
        if (r <= 0) return 0;
    }
    return 1;
}

/* Muestra los equipos y pide un ID (0 = todos). Devuelve 0 si se cancela o no existe. */
static int pedir_equipo_o_todos(sqlite3 *db, long *id) {
    sqlite3_stmt *st = preparar(db, "SELECT id, nombre, estado FROM equipos ORDER BY id;");
    int rc;
    int filas = 0;

    if (st == NULL) return 0;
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
        printf("No hay equipos registrados.\n");
        return 0;
    }
    if (!utils_leer_entero("\nID del equipo (0 = todos): ", 0, ID_MAXIMO, id)) return 0;
    if (*id > 0) {
        int r = existe(db, "SELECT COUNT(*) FROM equipos WHERE id = ?;", *id);

        if (r == 0) printf("No existe un equipo con ID %ld.\n", *id);
        if (r <= 0) return 0;
    }
    return 1;
}

/* Muestra los mantenimientos y pide un ID (0 = todos). Devuelve 0 si se cancela o no existe. */
static int pedir_mantenimiento_o_todos(sqlite3 *db, long *id) {
    sqlite3_stmt *st = preparar(db,
        "SELECT m.id, m.fecha, e.nombre, m.tipo, m.descripcion "
        "FROM mantenimientos m JOIN equipos e ON e.id = m.equipo_id "
        "ORDER BY m.fecha DESC, m.id DESC;");
    int rc;
    int filas = 0;

    if (st == NULL) return 0;
    printf("\nMantenimientos registrados:\n");
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        char fecha[16];

        utils_fecha_para_mostrar(texto_col(st, 1), fecha, sizeof fecha);
        printf("  %-5d %-11s %-22s %-11s %s\n", sqlite3_column_int(st, 0), fecha,
               texto_col(st, 2), texto_col(st, 3), texto_col(st, 4));
        filas++;
    }
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al leer los mantenimientos: %s\n", sqlite3_errmsg(db));
        sqlite3_finalize(st);
        return 0;
    }
    sqlite3_finalize(st);
    if (filas == 0) {
        printf("No hay mantenimientos registrados.\n");
        return 0;
    }
    if (!utils_leer_entero("\nID del mantenimiento (0 = todos): ", 0, ID_MAXIMO, id)) return 0;
    if (*id > 0) {
        int r = existe(db, "SELECT COUNT(*) FROM mantenimientos WHERE id = ?;", *id);

        if (r == 0) printf("No existe un mantenimiento con ID %ld.\n", *id);
        if (r <= 0) return 0;
    }
    return 1;
}

/* ---------- 1. Equipos por estado ---------- */

static void reporte_equipos_por_estado(sqlite3 *db) {
    sqlite3_stmt *st = preparar(db,
        "SELECT estado, id, nombre, tipo, ubicacion FROM equipos "
        "ORDER BY CASE estado WHEN 'Operativo' THEN 1 WHEN 'En mantenimiento' THEN 2 ELSE 3 END, "
        "nombre;");
    char estado_actual[32] = "";
    int rc;
    int total = 0;
    int en_grupo = 0;

    if (st == NULL) return;
    printf("\n=== EQUIPOS AGRUPADOS POR ESTADO ===\n");
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        const char *estado = texto_col(st, 0);

        if (strcmp(estado, estado_actual) != 0) {
            if (en_grupo > 0) {
                printf("  Subtotal: %d\n", en_grupo);
            }
            printf("\n%s\n", estado);
            snprintf(estado_actual, sizeof estado_actual, "%s", estado);
            en_grupo = 0;
        }
        printf("  %-5d %-26s %-13s %s\n", sqlite3_column_int(st, 1), texto_col(st, 2),
               texto_col(st, 3), o_guion(texto_col(st, 4)));
        en_grupo++;
        total++;
    }
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al leer los equipos: %s\n", sqlite3_errmsg(db));
    } else if (total == 0) {
        printf("No hay equipos registrados.\n");
    } else {
        printf("  Subtotal: %d\n\nTotal de equipos: %d\n", en_grupo, total);
    }
    sqlite3_finalize(st);
}

/* ---------- 2 y 3. Existencias ---------- */

static void reporte_existencias(sqlite3 *db, int solo_bajo_minimo) {
    sqlite3_stmt *st = preparar(db, solo_bajo_minimo
        ? "SELECT codigo, nombre, categoria, cantidad_milesimas, unidad, stock_minimo_milesimas "
          "FROM productos WHERE cantidad_milesimas < stock_minimo_milesimas ORDER BY nombre;"
        : "SELECT codigo, nombre, categoria, cantidad_milesimas, unidad, stock_minimo_milesimas "
          "FROM productos ORDER BY nombre;");
    int rc;
    int filas = 0;
    int bajo = 0;

    if (st == NULL) return;
    printf(solo_bajo_minimo ? "\n=== PRODUCTOS POR DEBAJO DEL STOCK MÍNIMO ===\n"
                            : "\n=== EXISTENCIAS DEL INVENTARIO ===\n");
    printf("%-14s %-26s %-20s %-16s %-14s %s\n",
           "CÓDIGO", "NOMBRE", "CATEGORÍA", "EXISTENCIA", "MÍNIMO", "ESTADO");
    printf("-------------- -------------------------- -------------------- ---------------- "
           "-------------- ------------\n");
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        long long cantidad = sqlite3_column_int64(st, 3);
        long long minimo = sqlite3_column_int64(st, 5);
        char texto_cantidad[32];
        char texto_minimo[32];
        char existencia[64];
        char piso[64];

        utils_formatear_cantidad(cantidad, texto_cantidad, sizeof texto_cantidad);
        utils_formatear_cantidad(minimo, texto_minimo, sizeof texto_minimo);
        snprintf(existencia, sizeof existencia, "%s %s", texto_cantidad, texto_col(st, 4));
        snprintf(piso, sizeof piso, "%s %s", texto_minimo, texto_col(st, 4));
        printf("%-14s %-26s %-20s %-16s %-14s %s\n", texto_col(st, 0), texto_col(st, 1),
               texto_col(st, 2), existencia, piso, cantidad < minimo ? "BAJO MÍNIMO" : "OK");
        filas++;
        if (cantidad < minimo) {
            bajo++;
        }
    }
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al leer los productos: %s\n", sqlite3_errmsg(db));
    } else if (filas == 0) {
        printf(solo_bajo_minimo ? "Ningún producto está por debajo de su stock mínimo.\n"
                                : "No hay productos registrados.\n");
    } else {
        printf("\nProductos listados: %d. Por debajo del stock mínimo: %d.\n", filas, bajo);
    }
    sqlite3_finalize(st);
}

/* ---------- 4. Movimientos por producto o fechas ---------- */

static void reporte_movimientos(sqlite3 *db) {
    long producto_id;
    char desde[11];
    char hasta[11];
    sqlite3_stmt *st;
    int rc;
    int filas = 0;

    printf("\n--- Movimientos de inventario ---\n");
    if (!pedir_producto_o_todos(db, &producto_id)) return;
    if (!utils_leer_fecha("Desde DD/MM/AAAA (Enter = sin límite): ", FECHA_OPCIONAL,
                          desde, sizeof desde)) return;
    if (!utils_leer_fecha("Hasta DD/MM/AAAA (Enter = sin límite): ", FECHA_OPCIONAL,
                          hasta, sizeof hasta)) return;
    if (desde[0] != '\0' && hasta[0] != '\0' && strcmp(desde, hasta) > 0) {
        printf("La fecha inicial es posterior a la final. Intenta de nuevo.\n");
        return;
    }

    st = preparar(db,
        "SELECT m.id, m.fecha, m.tipo, m.es_devolucion, p.codigo, m.cantidad_milesimas, p.unidad, "
        "m.motivo, e.nombre, m.mantenimiento_id "
        "FROM movimientos m JOIN productos p ON p.id = m.producto_id "
        "LEFT JOIN equipos e ON e.id = m.equipo_id "
        "WHERE (?1 = 0 OR m.producto_id = ?1) AND (?2 = '' OR m.fecha >= ?2) "
        "AND (?3 = '' OR m.fecha <= ?3) ORDER BY m.fecha, m.id;");
    if (st == NULL) return;
    sqlite3_bind_int(st, 1, (int)producto_id);
    sqlite3_bind_text(st, 2, desde, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 3, hasta, -1, SQLITE_TRANSIENT);

    printf("\n=== MOVIMIENTOS DE INVENTARIO ===\n");
    printf("%-5s %-11s %-12s %-14s %-16s %s\n", "ID", "FECHA", "TIPO", "PRODUCTO", "CANTIDAD", "MOTIVO");
    printf("----- ----------- ------------ -------------- ---------------- ------\n");
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        char fecha[16];
        char cantidad[32];
        char texto_cantidad[64];
        const char *tipo = texto_col(st, 2);
        int entrada = strcmp(tipo, "Entrada") == 0;

        utils_fecha_para_mostrar(texto_col(st, 1), fecha, sizeof fecha);
        utils_formatear_cantidad(sqlite3_column_int64(st, 5), cantidad, sizeof cantidad);
        snprintf(texto_cantidad, sizeof texto_cantidad, "%s%s %s", entrada ? "+" : "-", cantidad,
                 texto_col(st, 6));
        printf("%-5d %-11s %-12s %-14s %-16s %s", sqlite3_column_int(st, 0), fecha,
               sqlite3_column_int(st, 3) == 1 ? "Devolución" : tipo, texto_col(st, 4),
               texto_cantidad, texto_col(st, 7));
        if (texto_col(st, 8)[0] != '\0') {
            printf("  [Equipo: %s", texto_col(st, 8));
            if (sqlite3_column_int(st, 9) > 0) {
                printf(", mantenimiento #%d", sqlite3_column_int(st, 9));
            }
            printf("]");
        }
        printf("\n");
        filas++;
    }
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al leer los movimientos: %s\n", sqlite3_errmsg(db));
    } else if (filas == 0) {
        printf("No hay movimientos con esos filtros.\n");
    } else {
        printf("\nTotal: %d movimiento(s).\n", filas);
    }
    sqlite3_finalize(st);
}

/* ---------- 5. Historial de mantenimiento ---------- */

static void reporte_mantenimiento(sqlite3 *db) {
    long equipo_id;
    sqlite3_stmt *st;
    int rc;
    int filas = 0;
    int en_equipo = 0;
    int ultimo_equipo = -1;

    printf("\n--- Historial de mantenimiento ---\n");
    if (!pedir_equipo_o_todos(db, &equipo_id)) return;

    st = preparar(db,
        "SELECT e.id, e.nombre, m.id, m.fecha, m.tipo, m.descripcion, m.observaciones, m.tecnico "
        "FROM mantenimientos m JOIN equipos e ON e.id = m.equipo_id "
        "WHERE (?1 = 0 OR e.id = ?1) ORDER BY e.nombre, m.fecha DESC, m.id DESC;");
    if (st == NULL) return;
    sqlite3_bind_int(st, 1, (int)equipo_id);

    printf("\n=== HISTORIAL DE MANTENIMIENTO ===\n");
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        char fecha[16];

        if (sqlite3_column_int(st, 0) != ultimo_equipo) {
            if (en_equipo > 0) {
                printf("  Subtotal: %d mantenimiento(s)\n", en_equipo);
            }
            printf("\n%s\n", texto_col(st, 1));
            ultimo_equipo = sqlite3_column_int(st, 0);
            en_equipo = 0;
        }
        utils_fecha_para_mostrar(texto_col(st, 3), fecha, sizeof fecha);
        printf("  #%d  %s  %s\n", sqlite3_column_int(st, 2), fecha, texto_col(st, 4));
        printf("      Trabajo realizado: %s\n", texto_col(st, 5));
        if (texto_col(st, 6)[0] != '\0') {
            printf("      Observaciones:     %s\n", texto_col(st, 6));
        }
        if (texto_col(st, 7)[0] != '\0') {
            printf("      Técnico:           %s\n", texto_col(st, 7));
        }
        en_equipo++;
        filas++;
    }
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al leer el historial: %s\n", sqlite3_errmsg(db));
    } else if (filas == 0) {
        printf("No hay mantenimientos registrados%s.\n", equipo_id > 0 ? " para ese equipo" : "");
    } else {
        printf("  Subtotal: %d mantenimiento(s)\n\nTotal: %d mantenimiento(s).\n", en_equipo, filas);
    }
    sqlite3_finalize(st);
}

/* ---------- 6. Materiales utilizados ---------- */

static void imprimir_linea_material(sqlite3_stmt *st, int col_codigo) {
    char retirado[32];
    char devuelto[32];
    char usado[32];
    long long r = sqlite3_column_int64(st, col_codigo + 3);
    long long d = sqlite3_column_int64(st, col_codigo + 4);

    utils_formatear_cantidad(r, retirado, sizeof retirado);
    utils_formatear_cantidad(d, devuelto, sizeof devuelto);
    utils_formatear_cantidad(r - d, usado, sizeof usado);
    printf("  %-14s %-26s retirado %s, devuelto %s, usado %s %s\n", texto_col(st, col_codigo),
           texto_col(st, col_codigo + 1), retirado, devuelto, usado, texto_col(st, col_codigo + 2));
}

static void materiales_por_equipo(sqlite3 *db) {
    long equipo_id;
    sqlite3_stmt *st;
    int rc;
    int filas = 0;
    int ultimo = -1;

    if (!pedir_equipo_o_todos(db, &equipo_id)) return;
    st = preparar(db,
        "SELECT e.id, e.nombre, "
        "p.codigo, p.nombre, p.unidad, "
        "SUM(CASE WHEN m.tipo = 'Salida' THEN m.cantidad_milesimas ELSE 0 END), "
        "SUM(CASE WHEN m.es_devolucion = 1 THEN m.cantidad_milesimas ELSE 0 END) "
        "FROM movimientos m JOIN equipos e ON e.id = m.equipo_id "
        "JOIN productos p ON p.id = m.producto_id "
        "WHERE (?1 = 0 OR e.id = ?1) GROUP BY e.id, p.id "
        "HAVING SUM(CASE WHEN m.tipo = 'Salida' THEN 1 ELSE 0 END) > 0 "
        "ORDER BY e.nombre, p.nombre;");
    if (st == NULL) return;
    sqlite3_bind_int(st, 1, (int)equipo_id);

    printf("\n=== MATERIALES UTILIZADOS POR EQUIPO ===\n");
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        if (sqlite3_column_int(st, 0) != ultimo) {
            printf("\nEquipo: %s\n", texto_col(st, 1));
            ultimo = sqlite3_column_int(st, 0);
        }
        imprimir_linea_material(st, 2);
        filas++;
    }
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al calcular los materiales: %s\n", sqlite3_errmsg(db));
    } else if (filas == 0) {
        printf("No hay materiales retirados para %s.\n", equipo_id > 0 ? "ese equipo" : "ningún equipo");
    } else {
        printf("\nUsado = retirado - devuelto.\n");
    }
    sqlite3_finalize(st);
}

static void materiales_por_mantenimiento(sqlite3 *db) {
    long mant_id;
    sqlite3_stmt *st;
    int rc;
    int filas = 0;
    int ultimo = -1;

    if (!pedir_mantenimiento_o_todos(db, &mant_id)) return;
    st = preparar(db,
        "SELECT mt.id, mt.fecha, e.nombre, mt.tipo, "
        "p.codigo, p.nombre, p.unidad, "
        "SUM(CASE WHEN m.tipo = 'Salida' THEN m.cantidad_milesimas ELSE 0 END), "
        "SUM(CASE WHEN m.es_devolucion = 1 THEN m.cantidad_milesimas ELSE 0 END) "
        "FROM movimientos m JOIN mantenimientos mt ON mt.id = m.mantenimiento_id "
        "JOIN equipos e ON e.id = mt.equipo_id JOIN productos p ON p.id = m.producto_id "
        "WHERE (?1 = 0 OR mt.id = ?1) GROUP BY mt.id, p.id "
        "HAVING SUM(CASE WHEN m.tipo = 'Salida' THEN 1 ELSE 0 END) > 0 "
        "ORDER BY mt.fecha DESC, mt.id DESC, p.nombre;");
    if (st == NULL) return;
    sqlite3_bind_int(st, 1, (int)mant_id);

    printf("\n=== MATERIALES UTILIZADOS POR MANTENIMIENTO ===\n");
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        if (sqlite3_column_int(st, 0) != ultimo) {
            char fecha[16];

            utils_fecha_para_mostrar(texto_col(st, 1), fecha, sizeof fecha);
            printf("\nMantenimiento #%d (%s) - %s - %s\n", sqlite3_column_int(st, 0), fecha,
                   texto_col(st, 2), texto_col(st, 3));
            ultimo = sqlite3_column_int(st, 0);
        }
        imprimir_linea_material(st, 4);
        filas++;
    }
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al calcular los materiales: %s\n", sqlite3_errmsg(db));
    } else if (filas == 0) {
        printf("No hay materiales retirados para %s.\n",
               mant_id > 0 ? "ese mantenimiento" : "ningún mantenimiento");
    } else {
        printf("\nUsado = retirado - devuelto.\n");
    }
    sqlite3_finalize(st);
}

static void reporte_materiales(sqlite3 *db) {
    long opcion;

    printf("\n--- Materiales utilizados ---\n"
           "1) Por equipo\n"
           "2) Por mantenimiento\n"
           "0) Cancelar\n");
    if (!utils_leer_entero("Opción: ", 0, 2, &opcion)) return;
    if (opcion == 1) {
        materiales_por_equipo(db);
    } else if (opcion == 2) {
        materiales_por_mantenimiento(db);
    }
}

void reportes_menu(sqlite3 *db) {
    long opcion;

    do {
        printf("\n===== REPORTES =====\n"
               "1) Equipos por estado\n"
               "2) Existencias del inventario\n"
               "3) Productos por debajo del stock mínimo\n"
               "4) Movimientos (por producto o por fechas)\n"
               "5) Historial de mantenimiento\n"
               "6) Materiales utilizados (por equipo o mantenimiento)\n"
               "0) Volver al menú principal\n");
        if (!utils_leer_entero("Opción: ", 0, 6, &opcion)) {
            return;   /* se acabó la entrada */
        }
        switch (opcion) {
            case 1: reporte_equipos_por_estado(db); break;
            case 2: reporte_existencias(db, 0);     break;
            case 3: reporte_existencias(db, 1);     break;
            case 4: reporte_movimientos(db);        break;
            case 5: reporte_mantenimiento(db);      break;
            case 6: reporte_materiales(db);         break;
            default: break;
        }
    } while (opcion != 0);
}
