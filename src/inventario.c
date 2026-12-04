#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "inventario.h"
#include "utils.h"

#define ID_MAXIMO 2147483647L

/* Listas fijas: deben coincidir con los CHECK de la tabla productos. */
static const char *const CATEGORIAS[] = {
    "Sensor", "Microcontrolador", "Motor", "Resistencia", "Condensador", "Cable",
    "Actuador", "Controlador o driver", "Herramienta", "Material eléctrico", "Otro"
};
static const char *const UNIDADES[] = {
    "Pieza", "Metro", "Gramo", "Kilogramo", "Litro", "Rollo", "Paquete"
};
#define N_CATEGORIAS ((int)(sizeof CATEGORIAS / sizeof CATEGORIAS[0]))
#define N_UNIDADES   ((int)(sizeof UNIDADES / sizeof UNIDADES[0]))

/* Un producto en memoria. Las cantidades van en milesimas (2.5 -> 2500). */
typedef struct {
    long id;
    char codigo[41];
    char nombre[101];
    int  categoria;          /* posicion en CATEGORIAS (-1 = sin elegir) */
    char descripcion[301];
    long long cantidad;      /* existencia actual, en milesimas          */
    int  unidad;             /* posicion en UNIDADES (-1 = sin elegir)   */
    long long minimo;        /* stock minimo, en milesimas               */
    char ubicacion[101];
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

/* Ejecuta SQL fijo (BEGIN, COMMIT...). Devuelve 1 si salio bien. */
static int ejecutar(sqlite3 *db, const char *sql) {
    char *mensaje = NULL;

    if (sqlite3_exec(db, sql, NULL, NULL, &mensaje) != SQLITE_OK) {
        fprintf(stderr, "Error de la base de datos: %s\n", mensaje);
        sqlite3_free(mensaje);
        return 0;
    }
    return 1;
}

static void mostrar_error_db(sqlite3 *db) {
    if (sqlite3_extended_errcode(db) == SQLITE_CONSTRAINT_UNIQUE) {
        printf("Error: ya existe un producto con ese código.\n");
    } else {
        fprintf(stderr, "Error de la base de datos: %s\n", sqlite3_errmsg(db));
    }
}

static void bind_texto(sqlite3_stmt *st, int pos, const char *texto) {
    if (texto[0] == '\0') {
        sqlite3_bind_null(st, pos);
    } else {
        sqlite3_bind_text(st, pos, texto, -1, SQLITE_TRANSIENT);
    }
}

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

/* Pieza, Rollo y Paquete solo admiten cantidades enteras. */
static int es_unidad_entera(int unidad) {
    return unidad >= 0 &&
           (strcmp(UNIDADES[unidad], "Pieza") == 0 ||
            strcmp(UNIDADES[unidad], "Rollo") == 0 ||
            strcmp(UNIDADES[unidad], "Paquete") == 0);
}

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

/* Al registrar escribe el dato; al editar, Enter conserva y "-" borra (si es opcional). */
static int pedir_campo(const char *etiqueta, char *valor, size_t n, int obligatorio, int edicion) {
    char prompt[256];
    char buf[320];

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
            return 1;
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

/*
 * Pide los datos del producto. 'unidad_editable' = 0 cuando el producto ya tiene
 * movimientos (la unidad queda bloqueada). La existencia NO se pide aqui:
 * solo cambia con movimientos. Devuelve 0 si se cancela.
 */
static int pedir_producto(Producto *p, int edicion, int unidad_editable) {
    int r;
    int entero;

    if (!pedir_campo("Código", p->codigo, sizeof p->codigo, 1, edicion)) return 0;
    if (!pedir_campo("Nombre", p->nombre, sizeof p->nombre, 1, edicion)) return 0;

    r = elegir_de_lista("Categoría:", CATEGORIAS, N_CATEGORIAS, edicion ? p->categoria : -1);
    if (r < 0) return 0;
    p->categoria = r;

    if (!pedir_campo("Descripción", p->descripcion, sizeof p->descripcion, 0, edicion)) return 0;

    if (!edicion || unidad_editable) {
        r = elegir_de_lista("Unidad de medida:", UNIDADES, N_UNIDADES, edicion ? p->unidad : -1);
        if (r < 0) return 0;
        p->unidad = r;
    } else {
        printf("Unidad de medida: %s (no se puede cambiar: el producto ya tiene movimientos)\n",
               UNIDADES[p->unidad]);
    }

    entero = es_unidad_entera(p->unidad);
    if (!edicion) {
        if (!utils_leer_cantidad("Stock mínimo (0 = sin mínimo): ", entero, 1, &p->minimo)) return 0;
    } else {
        char actual[32];
        int cambiar;

        utils_formatear_cantidad(p->minimo, actual, sizeof actual);
        printf("Stock mínimo actual: %s %s\n", actual, UNIDADES[p->unidad]);
        if (entero && p->minimo % 1000 != 0) {
            printf("La unidad elegida solo admite enteros: ingresa un nuevo stock mínimo.\n");
            cambiar = 1;
        } else {
            cambiar = utils_confirmar("¿Cambiarlo? (S/N): ");
        }
        if (cambiar && !utils_leer_cantidad("Nuevo stock mínimo: ", entero, 1, &p->minimo)) return 0;
    }

    return pedir_campo("Ubicación", p->ubicacion, sizeof p->ubicacion, 0, edicion);
}

/* Orden de los 7 datos: codigo, nombre, categoria, descripcion, unidad, stock minimo, ubicacion. */
static void bind_producto(sqlite3_stmt *st, const Producto *p) {
    sqlite3_bind_text(st, 1, p->codigo, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, p->nombre, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 3, CATEGORIAS[p->categoria], -1, SQLITE_TRANSIENT);
    bind_texto(st, 4, p->descripcion);
    sqlite3_bind_text(st, 5, UNIDADES[p->unidad], -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(st, 6, p->minimo);
    bind_texto(st, 7, p->ubicacion);
}

/* Devuelve 1 si existe, 0 si no existe, -1 si hubo error. */
static int cargar_producto(sqlite3 *db, long id, Producto *p) {
    sqlite3_stmt *st = preparar(db,
        "SELECT id, codigo, nombre, categoria, descripcion, cantidad_milesimas, unidad, "
        "stock_minimo_milesimas, ubicacion FROM productos WHERE id = ?;");
    int rc;
    int resultado = 0;
    char texto[48];

    if (st == NULL) return -1;
    sqlite3_bind_int(st, 1, (int)id);

    rc = sqlite3_step(st);
    if (rc == SQLITE_ROW) {
        memset(p, 0, sizeof *p);
        p->id = sqlite3_column_int(st, 0);
        copiar_columna(p->codigo, sizeof p->codigo, st, 1);
        copiar_columna(p->nombre, sizeof p->nombre, st, 2);
        copiar_columna(texto, sizeof texto, st, 3);
        p->categoria = indice_en_lista(texto, CATEGORIAS, N_CATEGORIAS);
        copiar_columna(p->descripcion, sizeof p->descripcion, st, 4);
        p->cantidad = sqlite3_column_int64(st, 5);
        copiar_columna(texto, sizeof texto, st, 6);
        p->unidad = indice_en_lista(texto, UNIDADES, N_UNIDADES);
        p->minimo = sqlite3_column_int64(st, 7);
        copiar_columna(p->ubicacion, sizeof p->ubicacion, st, 8);
        resultado = 1;
    } else if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al leer el producto: %s\n", sqlite3_errmsg(db));
        resultado = -1;
    }
    sqlite3_finalize(st);
    return resultado;
}

/* Cuenta los movimientos de un producto; -1 si hubo error. */
static int contar_movimientos(sqlite3 *db, long id) {
    sqlite3_stmt *st = preparar(db, "SELECT COUNT(*) FROM movimientos WHERE producto_id = ?;");
    int cantidad = -1;

    if (st == NULL) return -1;
    sqlite3_bind_int(st, 1, (int)id);
    if (sqlite3_step(st) == SQLITE_ROW) {
        cantidad = sqlite3_column_int(st, 0);
    } else {
        fprintf(stderr, "Error al contar los movimientos: %s\n", sqlite3_errmsg(db));
    }
    sqlite3_finalize(st);
    return cantidad;
}

static void imprimir_detalle(const Producto *p) {
    char cantidad[32];
    char minimo[32];
    const char *unidad = p->unidad >= 0 ? UNIDADES[p->unidad] : "";

    utils_formatear_cantidad(p->cantidad, cantidad, sizeof cantidad);
    utils_formatear_cantidad(p->minimo, minimo, sizeof minimo);
    printf("  ID:             %ld\n", p->id);
    printf("  Código:         %s\n", p->codigo);
    printf("  Nombre:         %s\n", p->nombre);
    printf("  Categoría:      %s\n", p->categoria >= 0 ? CATEGORIAS[p->categoria] : "-");
    printf("  Descripción:    %s\n", o_guion(p->descripcion));
    printf("  Existencia:     %s %s\n", cantidad, unidad);
    printf("  Stock mínimo:   %s %s\n", minimo, unidad);
    printf("  Unidad:         %s\n", p->unidad >= 0 ? UNIDADES[p->unidad] : "-");
    printf("  Ubicación:      %s\n", o_guion(p->ubicacion));
}

static int pedir_id(const char *mensaje, long *id) {
    if (!utils_leer_entero(mensaje, 0, ID_MAXIMO, id) || *id == 0) {
        return 0;
    }
    return 1;
}

/* Consulta de 6 columnas: id, codigo, nombre, categoria, cantidad_milesimas, unidad. */
static void imprimir_tabla(sqlite3 *db, sqlite3_stmt *st, const char *si_vacio) {
    int filas = 0;
    int rc;

    printf("\n%-5s %-12s %-26s %-20s %s\n", "ID", "CÓDIGO", "NOMBRE", "CATEGORÍA", "EXISTENCIA");
    printf("----- ------------ -------------------------- -------------------- ----------\n");
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        char cantidad[32];

        utils_formatear_cantidad(sqlite3_column_int64(st, 4), cantidad, sizeof cantidad);
        printf("%-5d %-12s %-26s %-20s %s %s\n",
               sqlite3_column_int(st, 0),
               (const char *)sqlite3_column_text(st, 1),
               (const char *)sqlite3_column_text(st, 2),
               (const char *)sqlite3_column_text(st, 3),
               cantidad,
               (const char *)sqlite3_column_text(st, 5));
        filas++;
    }
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al leer los productos: %s\n", sqlite3_errmsg(db));
        return;
    }
    if (filas == 0) {
        printf("%s\n", si_vacio);
    }
}

/* ---------- opciones del menu ---------- */

static void registrar(sqlite3 *db) {
    Producto p;
    long long inicial;
    long long nuevo_id;
    sqlite3_stmt *st;

    memset(&p, 0, sizeof p);
    p.categoria = -1;
    p.unidad = -1;

    printf("\n--- Registrar producto ---\n");
    if (!pedir_producto(&p, 0, 1)) return;
    if (!utils_leer_cantidad("Existencia inicial (0 = ninguna): ",
                             es_unidad_entera(p.unidad), 1, &inicial)) return;

    /* Producto y existencia inicial se guardan juntos o no se guarda nada. */
    if (!ejecutar(db, "BEGIN;")) return;

    st = preparar(db,
        "INSERT INTO productos (codigo, nombre, categoria, descripcion, unidad, "
        "stock_minimo_milesimas, ubicacion) VALUES (?, ?, ?, ?, ?, ?, ?);");
    if (st == NULL) {
        ejecutar(db, "ROLLBACK;");
        return;
    }
    bind_producto(st, &p);
    if (sqlite3_step(st) != SQLITE_DONE) {
        mostrar_error_db(db);
        sqlite3_finalize(st);
        ejecutar(db, "ROLLBACK;");
        return;
    }
    nuevo_id = sqlite3_last_insert_rowid(db);
    sqlite3_finalize(st);

    if (inicial > 0) {
        st = preparar(db,
            "INSERT INTO movimientos (producto_id, tipo, cantidad_milesimas, fecha, motivo) "
            "VALUES (?, 'Entrada', ?, date('now','localtime'), 'Existencia inicial');");
        if (st == NULL) {
            ejecutar(db, "ROLLBACK;");
            return;
        }
        sqlite3_bind_int64(st, 1, nuevo_id);
        sqlite3_bind_int64(st, 2, inicial);
        if (sqlite3_step(st) != SQLITE_DONE) {
            mostrar_error_db(db);
            sqlite3_finalize(st);
            ejecutar(db, "ROLLBACK;");
            return;
        }
        sqlite3_finalize(st);
    }

    if (!ejecutar(db, "COMMIT;")) {
        ejecutar(db, "ROLLBACK;");
        return;
    }
    printf("Producto registrado con ID %lld.\n", nuevo_id);
}

static void listar(sqlite3 *db) {
    sqlite3_stmt *st = preparar(db,
        "SELECT id, codigo, nombre, categoria, cantidad_milesimas, unidad "
        "FROM productos ORDER BY nombre;");

    if (st == NULL) return;
    imprimir_tabla(db, st, "No hay productos registrados.");
    sqlite3_finalize(st);
}

static void buscar(sqlite3 *db) {
    char texto[101];
    sqlite3_stmt *st;

    printf("\n--- Buscar productos ---\n");
    if (!utils_leer_texto("Nombre o código (o parte): ", texto, sizeof texto, 1)) return;

    st = preparar(db,
        "SELECT id, codigo, nombre, categoria, cantidad_milesimas, unidad FROM productos "
        "WHERE instr(lower(nombre), lower(?1)) > 0 OR instr(lower(codigo), lower(?1)) > 0 "
        "ORDER BY nombre;");
    if (st == NULL) return;
    sqlite3_bind_text(st, 1, texto, -1, SQLITE_TRANSIENT);
    imprimir_tabla(db, st, "No se encontraron productos con ese nombre o código.");
    sqlite3_finalize(st);
}

static void detalle(sqlite3 *db) {
    long id;
    Producto p;
    int r;

    printf("\n--- Detalle de un producto ---\n");
    if (!pedir_id("ID del producto (0 = cancelar): ", &id)) return;

    r = cargar_producto(db, id, &p);
    if (r == 0) {
        printf("No existe un producto con ID %ld.\n", id);
    } else if (r > 0) {
        printf("\n");
        imprimir_detalle(&p);
    }
}

static void actualizar(sqlite3 *db) {
    long id;
    Producto p;
    sqlite3_stmt *st;
    int r;
    int movimientos;

    printf("\n--- Actualizar producto ---\n");
    if (!pedir_id("ID del producto (0 = cancelar): ", &id)) return;

    r = cargar_producto(db, id, &p);
    if (r == 0) {
        printf("No existe un producto con ID %ld.\n", id);
        return;
    }
    if (r < 0) return;

    movimientos = contar_movimientos(db, id);
    if (movimientos < 0) return;

    printf("\nDatos actuales:\n");
    imprimir_detalle(&p);
    printf("\nLa existencia no se edita aquí: cambia con los movimientos de entrada y salida.\n");
    printf("Enter = mantener el valor actual. Escribe - para borrar un dato opcional.\n");
    if (!pedir_producto(&p, 1, movimientos == 0)) return;

    st = preparar(db,
        "UPDATE productos SET codigo = ?, nombre = ?, categoria = ?, descripcion = ?, "
        "unidad = ?, stock_minimo_milesimas = ?, ubicacion = ? WHERE id = ?;");
    if (st == NULL) return;
    bind_producto(st, &p);
    sqlite3_bind_int(st, 8, (int)id);

    if (sqlite3_step(st) == SQLITE_DONE) {
        printf("Producto %ld actualizado.\n", id);
    } else {
        mostrar_error_db(db);
    }
    sqlite3_finalize(st);
}

static void eliminar(sqlite3 *db) {
    long id;
    Producto p;
    sqlite3_stmt *st;
    int r;
    int movimientos;
    char pregunta[250];

    printf("\n--- Eliminar producto ---\n");
    if (!pedir_id("ID del producto (0 = cancelar): ", &id)) return;

    r = cargar_producto(db, id, &p);
    if (r == 0) {
        printf("No existe un producto con ID %ld.\n", id);
        return;
    }
    if (r < 0) return;

    movimientos = contar_movimientos(db, id);
    if (movimientos < 0) return;
    if (movimientos > 0) {
        printf("No se puede eliminar el producto \"%s\": tiene %d movimiento(s) de inventario "
               "registrado(s).\nSe conservan para no perder el historial.\n",
               p.nombre, movimientos);
        return;
    }

    snprintf(pregunta, sizeof pregunta, "¿Eliminar el producto \"%s\" (ID %ld)? (S/N): ", p.nombre, id);
    if (!utils_confirmar(pregunta)) {
        printf("Operación cancelada.\n");
        return;
    }

    st = preparar(db, "DELETE FROM productos WHERE id = ?;");
    if (st == NULL) return;
    sqlite3_bind_int(st, 1, (int)id);
    if (sqlite3_step(st) == SQLITE_DONE) {
        printf("Producto eliminado.\n");
    } else {
        mostrar_error_db(db);
    }
    sqlite3_finalize(st);
}

void inventario_menu(sqlite3 *db) {
    long opcion;

    do {
        printf("\n===== INVENTARIO =====\n"
               "1) Registrar producto\n"
               "2) Listar productos\n"
               "3) Buscar por nombre o código\n"
               "4) Ver detalle de un producto\n"
               "5) Actualizar producto\n"
               "6) Eliminar producto\n"
               "0) Volver al menú principal\n");
        if (!utils_leer_entero("Opción: ", 0, 6, &opcion)) {
            return;   /* se acabó la entrada */
        }
        switch (opcion) {
            case 1: registrar(db);   break;
            case 2: listar(db);      break;
            case 3: buscar(db);      break;
            case 4: detalle(db);     break;
            case 5: actualizar(db);  break;
            case 6: eliminar(db);    break;
            default: break;
        }
    } while (opcion != 0);
}
