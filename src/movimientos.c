#include <stdio.h>
#include <string.h>
#include "movimientos.h"
#include "utils.h"

#define ID_MAXIMO 2147483647L

/* Un producto en memoria (solo lo necesario para registrar movimientos). */
typedef struct {
    long id;
    char codigo[41];
    char nombre[101];
    char unidad[16];
    long long cantidad;      /* existencia actual, en milesimas */
} Producto;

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

/* Pieza, Rollo y Paquete solo admiten cantidades enteras. */
static int es_unidad_entera(const char *unidad) {
    return strcmp(unidad, "Pieza") == 0 || strcmp(unidad, "Rollo") == 0 ||
           strcmp(unidad, "Paquete") == 0;
}

/* Enlaza un ID opcional: 0 significa "sin vinculo" y se guarda como NULL. */
static void bind_id_opcional(sqlite3_stmt *st, int pos, long id) {
    if (id > 0) {
        sqlite3_bind_int(st, pos, (int)id);
    } else {
        sqlite3_bind_null(st, pos);
    }
}

/*
 * Muestra los productos y pide el ID de uno. Devuelve 1 si se eligio un producto
 * que existe (lo deja cargado en *p), 0 si se cancela o no hay.
 */
static int elegir_producto(sqlite3 *db, Producto *p) {
    sqlite3_stmt *st = preparar(db,
        "SELECT id, codigo, nombre, cantidad_milesimas, unidad FROM productos ORDER BY nombre;");
    int rc;
    int filas = 0;
    long id;

    if (st == NULL) return 0;
    printf("\nProductos:\n");
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        char cantidad[32];

        utils_formatear_cantidad(sqlite3_column_int64(st, 3), cantidad, sizeof cantidad);
        printf("  %-5d %-12s %-26s %s %s\n", sqlite3_column_int(st, 0), texto_col(st, 1),
               texto_col(st, 2), cantidad, texto_col(st, 4));
        filas++;
    }
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al leer los productos: %s\n", sqlite3_errmsg(db));
        sqlite3_finalize(st);
        return 0;
    }
    sqlite3_finalize(st);

    if (filas == 0) {
        printf("No hay productos registrados. Registra uno primero en el módulo de inventario.\n");
        return 0;
    }
    if (!utils_leer_entero("\nID del producto (0 = cancelar): ", 0, ID_MAXIMO, &id) || id == 0) {
        return 0;
    }

    st = preparar(db,
        "SELECT id, codigo, nombre, unidad, cantidad_milesimas FROM productos WHERE id = ?;");
    if (st == NULL) return 0;
    sqlite3_bind_int(st, 1, (int)id);
    rc = sqlite3_step(st);
    if (rc == SQLITE_ROW) {
        memset(p, 0, sizeof *p);
        p->id = sqlite3_column_int(st, 0);
        snprintf(p->codigo, sizeof p->codigo, "%s", texto_col(st, 1));
        snprintf(p->nombre, sizeof p->nombre, "%s", texto_col(st, 2));
        snprintf(p->unidad, sizeof p->unidad, "%s", texto_col(st, 3));
        p->cantidad = sqlite3_column_int64(st, 4);
    } else if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al buscar el producto: %s\n", sqlite3_errmsg(db));
    }
    sqlite3_finalize(st);

    if (rc == SQLITE_DONE) {
        printf("No existe un producto con ID %ld.\n", id);
    }
    return rc == SQLITE_ROW;
}

/* Muestra los equipos y pide uno. Devuelve 1 si se eligio un equipo que existe. */
static int elegir_equipo(sqlite3 *db, long *id, char *nombre, size_t n) {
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
    if (!utils_leer_entero("\nID del equipo (0 = cancelar): ", 0, ID_MAXIMO, id) || *id == 0) {
        return 0;
    }

    st = preparar(db, "SELECT nombre FROM equipos WHERE id = ?;");
    if (st == NULL) return 0;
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

/*
 * Muestra los mantenimientos y pide uno. Devuelve 1 si existe y deja en
 * *equipo_id el equipo al que pertenece (el movimiento hereda ese equipo).
 */
static int elegir_mantenimiento(sqlite3 *db, long *id, long *equipo_id, char *equipo, size_t n) {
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
    if (!utils_leer_entero("\nID del mantenimiento (0 = cancelar): ", 0, ID_MAXIMO, id) || *id == 0) {
        return 0;
    }

    st = preparar(db,
        "SELECT m.equipo_id, e.nombre FROM mantenimientos m "
        "JOIN equipos e ON e.id = m.equipo_id WHERE m.id = ?;");
    if (st == NULL) return 0;
    sqlite3_bind_int(st, 1, (int)*id);
    rc = sqlite3_step(st);
    if (rc == SQLITE_ROW) {
        *equipo_id = sqlite3_column_int(st, 0);
        snprintf(equipo, n, "%s", texto_col(st, 1));
    } else if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al buscar el mantenimiento: %s\n", sqlite3_errmsg(db));
    }
    sqlite3_finalize(st);

    if (rc == SQLITE_DONE) {
        printf("No existe un mantenimiento con ID %ld.\n", *id);
    }
    return rc == SQLITE_ROW;
}

/*
 * Pregunta si el movimiento se vincula a un equipo o a un mantenimiento.
 * 'obligatorio' = 1 (devoluciones): no se ofrece la opcion "ninguno".
 * Deja los IDs en 0 si no hay vinculo. 'etiqueta' describe el vinculo para el resumen.
 * Devuelve 1 si se completo y 0 si se cancela.
 */
static int elegir_vinculo(sqlite3 *db, int obligatorio, long *equipo_id, long *mantenimiento_id,
                          char *etiqueta, size_t n) {
    long opcion;
    char nombre[101];

    *equipo_id = 0;
    *mantenimiento_id = 0;
    snprintf(etiqueta, n, "Ninguno");

    printf("\nVincular el movimiento a:\n");
    if (!obligatorio) {
        printf("  1) Ningún equipo ni mantenimiento\n");
    }
    printf("  2) Un equipo\n  3) Un mantenimiento\n");
    if (!utils_leer_entero("Opción: ", obligatorio ? 2 : 1, 3, &opcion)) return 0;

    if (opcion == 2) {
        if (!elegir_equipo(db, equipo_id, nombre, sizeof nombre)) return 0;
        snprintf(etiqueta, n, "Equipo: %s", nombre);
    } else if (opcion == 3) {
        if (!elegir_mantenimiento(db, mantenimiento_id, equipo_id, nombre, sizeof nombre)) return 0;
        snprintf(etiqueta, n, "Mantenimiento #%ld (equipo: %s)", *mantenimiento_id, nombre);
    }
    return 1;
}

/*
 * Cantidad neta retirada (salidas menos devoluciones) de un producto para un equipo
 * (por_mantenimiento = 0) o para un mantenimiento (por_mantenimiento = 1).
 * Devuelve -1 si hubo un error.
 */
static long long neto_retirado(sqlite3 *db, long producto_id, int por_mantenimiento, long vinculo_id) {
    static const char *const POR_EQUIPO =
        "SELECT COALESCE(SUM(CASE WHEN tipo = 'Salida' THEN cantidad_milesimas "
        "WHEN es_devolucion = 1 THEN -cantidad_milesimas ELSE 0 END), 0) "
        "FROM movimientos WHERE producto_id = ? AND equipo_id = ?;";
    static const char *const POR_MANTENIMIENTO =
        "SELECT COALESCE(SUM(CASE WHEN tipo = 'Salida' THEN cantidad_milesimas "
        "WHEN es_devolucion = 1 THEN -cantidad_milesimas ELSE 0 END), 0) "
        "FROM movimientos WHERE producto_id = ? AND mantenimiento_id = ?;";
    sqlite3_stmt *st = preparar(db, por_mantenimiento ? POR_MANTENIMIENTO : POR_EQUIPO);
    long long neto = -1;

    if (st == NULL) return -1;
    sqlite3_bind_int(st, 1, (int)producto_id);
    sqlite3_bind_int(st, 2, (int)vinculo_id);
    if (sqlite3_step(st) == SQLITE_ROW) {
        neto = sqlite3_column_int64(st, 0);
    } else {
        fprintf(stderr, "Error al calcular lo retirado: %s\n", sqlite3_errmsg(db));
    }
    sqlite3_finalize(st);
    return neto;
}

/* ---------- registrar movimientos ---------- */

/* Registra una entrada o una salida. Con es_devolucion = 1 es una entrada marcada como devolucion. */
static void registrar_movimiento(sqlite3 *db, const char *tipo, int es_devolucion) {
    Producto p;
    long long cantidad;
    long equipo_id;
    long mantenimiento_id;
    char fecha[11];
    char fecha_mostrar[16];
    char motivo[201];
    char vinculo[200];
    char existencia[32];
    char texto_cantidad[32];
    int es_salida = strcmp(tipo, "Salida") == 0;
    sqlite3_stmt *st;

    if (!elegir_producto(db, &p)) return;

    utils_formatear_cantidad(p.cantidad, existencia, sizeof existencia);
    printf("\nProducto: %s - %s. Existencia actual: %s %s\n", p.codigo, p.nombre, existencia, p.unidad);
    if (es_salida && p.cantidad == 0) {
        printf("No hay existencias de este producto: no se puede registrar una salida.\n");
        return;
    }

    for (;;) {
        if (!utils_leer_cantidad("Cantidad (0 = cancelar): ", es_unidad_entera(p.unidad), 1, &cantidad)) return;
        if (cantidad == 0) {
            printf("Operación cancelada.\n");
            return;
        }
        if (es_salida && cantidad > p.cantidad) {
            printf("Existencias insuficientes: solo hay %s %s.\n", existencia, p.unidad);
            continue;
        }
        break;
    }

    if (!utils_leer_fecha("Fecha DD/MM/AAAA (Enter = hoy): ",
                          FECHA_HOY_DEFECTO | FECHA_NO_FUTURA, fecha, sizeof fecha)) return;
    if (!utils_leer_texto("Motivo: ", motivo, sizeof motivo, 1)) return;
    if (!elegir_vinculo(db, es_devolucion, &equipo_id, &mantenimiento_id, vinculo, sizeof vinculo)) return;

    if (es_devolucion) {
        /* Una devolucion no puede superar lo retirado de este producto para ese equipo / mantenimiento. */
        long long neto = neto_retirado(db, p.id, 0, equipo_id);

        if (neto < 0) return;
        if (cantidad > neto) {
            utils_formatear_cantidad(neto, texto_cantidad, sizeof texto_cantidad);
            printf("La devolución supera lo retirado: de este producto se han retirado %s %s "
                   "(neto) para ese equipo.\n", texto_cantidad, p.unidad);
            return;
        }
        if (mantenimiento_id > 0) {
            neto = neto_retirado(db, p.id, 1, mantenimiento_id);
            if (neto < 0) return;
            if (cantidad > neto) {
                utils_formatear_cantidad(neto, texto_cantidad, sizeof texto_cantidad);
                printf("La devolución supera lo retirado: de este producto se han retirado %s %s "
                       "(neto) en ese mantenimiento.\n", texto_cantidad, p.unidad);
                return;
            }
        }
    }

    utils_formatear_cantidad(cantidad, texto_cantidad, sizeof texto_cantidad);
    utils_fecha_para_mostrar(fecha, fecha_mostrar, sizeof fecha_mostrar);
    printf("\nResumen del movimiento:\n");
    printf("  Producto:  %s - %s\n", p.codigo, p.nombre);
    printf("  Tipo:      %s%s\n", tipo, es_devolucion ? " (devolución de material)" : "");
    printf("  Cantidad:  %s %s\n", texto_cantidad, p.unidad);
    printf("  Fecha:     %s\n", fecha_mostrar);
    printf("  Motivo:    %s\n", motivo);
    printf("  Vínculo:   %s\n", vinculo);
    printf("Los movimientos no se pueden modificar ni eliminar después.\n");
    if (!utils_confirmar("¿Registrar? (S/N): ")) {
        printf("Operación cancelada.\n");
        return;
    }

    st = preparar(db,
        "INSERT INTO movimientos (producto_id, tipo, es_devolucion, cantidad_milesimas, fecha, "
        "motivo, equipo_id, mantenimiento_id) VALUES (?, ?, ?, ?, ?, ?, ?, ?);");
    if (st == NULL) return;
    sqlite3_bind_int(st, 1, (int)p.id);
    sqlite3_bind_text(st, 2, tipo, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(st, 3, es_devolucion);
    sqlite3_bind_int64(st, 4, cantidad);
    sqlite3_bind_text(st, 5, fecha, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 6, motivo, -1, SQLITE_TRANSIENT);
    bind_id_opcional(st, 7, equipo_id);
    bind_id_opcional(st, 8, mantenimiento_id);

    if (sqlite3_step(st) == SQLITE_DONE) {
        long long nuevo_id = sqlite3_last_insert_rowid(db);
        sqlite3_stmt *consulta;

        sqlite3_finalize(st);
        printf("Movimiento registrado con ID %lld.\n", nuevo_id);

        /* Los triggers ya actualizaron la existencia: la leemos para mostrarla. */
        consulta = preparar(db, "SELECT cantidad_milesimas FROM productos WHERE id = ?;");
        if (consulta != NULL) {
            sqlite3_bind_int(consulta, 1, (int)p.id);
            if (sqlite3_step(consulta) == SQLITE_ROW) {
                utils_formatear_cantidad(sqlite3_column_int64(consulta, 0), existencia, sizeof existencia);
                printf("Existencia actual de %s: %s %s.\n", p.nombre, existencia, p.unidad);
            }
            sqlite3_finalize(consulta);
        }
        return;
    }
    /* Los triggers de la base devuelven mensajes en español (existencias, fechas, devoluciones). */
    fprintf(stderr, "No se pudo registrar el movimiento: %s\n", sqlite3_errmsg(db));
    sqlite3_finalize(st);
}

/* ---------- consulta ---------- */

static void historial_producto(sqlite3 *db) {
    Producto p;
    sqlite3_stmt *st;
    int rc;
    int filas = 0;
    char existencia[32];

    printf("\n--- Historial de movimientos de un producto ---\n");
    if (!elegir_producto(db, &p)) return;

    st = preparar(db,
        "SELECT m.id, m.fecha, m.tipo, m.es_devolucion, m.cantidad_milesimas, m.motivo, "
        "e.nombre, m.mantenimiento_id "
        "FROM movimientos m LEFT JOIN equipos e ON e.id = m.equipo_id "
        "WHERE m.producto_id = ? ORDER BY m.fecha DESC, m.id DESC;");
    if (st == NULL) return;
    sqlite3_bind_int(st, 1, (int)p.id);

    printf("\nMovimientos de %s - %s:\n", p.codigo, p.nombre);
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        char fecha[16];
        char cantidad[32];
        int entrada = strcmp(texto_col(st, 2), "Entrada") == 0;
        int devolucion = sqlite3_column_int(st, 3) == 1;

        utils_fecha_para_mostrar(texto_col(st, 1), fecha, sizeof fecha);
        utils_formatear_cantidad(sqlite3_column_int64(st, 4), cantidad, sizeof cantidad);
        printf("\n  #%d  %s  %s%s  %s%s %s\n", sqlite3_column_int(st, 0), fecha,
               texto_col(st, 2), devolucion ? " (devolución)" : "",
               entrada ? "+" : "-", cantidad, p.unidad);
        printf("      Motivo: %s\n", texto_col(st, 5));
        if (texto_col(st, 6)[0] != '\0') {
            printf("      Equipo: %s", texto_col(st, 6));
            if (sqlite3_column_int(st, 7) > 0) {
                printf("  (mantenimiento #%d)", sqlite3_column_int(st, 7));
            }
            printf("\n");
        }
        filas++;
    }
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al leer los movimientos: %s\n", sqlite3_errmsg(db));
        sqlite3_finalize(st);
        return;
    }
    sqlite3_finalize(st);

    utils_formatear_cantidad(p.cantidad, existencia, sizeof existencia);
    if (filas == 0) {
        printf("Este producto no tiene movimientos registrados.\n");
    } else {
        printf("\nTotal: %d movimiento(s). Existencia actual: %s %s.\n", filas, existencia, p.unidad);
    }
}

void movimientos_menu(sqlite3 *db) {
    long opcion;

    do {
        printf("\n===== MOVIMIENTOS DE INVENTARIO =====\n"
               "1) Registrar entrada\n"
               "2) Registrar salida\n"
               "3) Registrar devolución de material\n"
               "4) Historial de un producto\n"
               "0) Volver al menú principal\n");
        if (!utils_leer_entero("Opción: ", 0, 4, &opcion)) {
            return;   /* se acabó la entrada */
        }
        switch (opcion) {
            case 1: printf("\n--- Registrar entrada ---\n");
                    registrar_movimiento(db, "Entrada", 0); break;
            case 2: printf("\n--- Registrar salida ---\n");
                    registrar_movimiento(db, "Salida", 0);  break;
            case 3: printf("\n--- Devolución de material ---\n");
                    registrar_movimiento(db, "Entrada", 1); break;
            case 4: historial_producto(db);                 break;
            default: break;
        }
    } while (opcion != 0);
}
