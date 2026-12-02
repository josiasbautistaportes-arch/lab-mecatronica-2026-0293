#include <stdio.h>
#include "db.h"

#define RUTA_BD "data/laboratorio.db"

/* Temporal: muestra cuantas tablas, triggers e indices tiene la base. */
static int mostrar_objetos(sqlite3 *db) {
    const char *sql =
        "SELECT type, COUNT(*) FROM sqlite_master "
        "WHERE name NOT LIKE 'sqlite_%' GROUP BY type ORDER BY type;";
    sqlite3_stmt *st = NULL;
    int rc;

    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        fprintf(stderr, "Error al preparar la consulta: %s\n", sqlite3_errmsg(db));
        return 1;
    }
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        printf("  %-8s %d\n", (const char *)sqlite3_column_text(st, 0),
               sqlite3_column_int(st, 1));
    }
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al leer los resultados: %s\n", sqlite3_errmsg(db));
        sqlite3_finalize(st);
        return 1;
    }
    sqlite3_finalize(st);
    return 0;
}

int main(void) {
    sqlite3 *db = NULL;

    printf("SQLite version: %s\n", sqlite3_libversion());

    if (db_abrir(&db, RUTA_BD) != 0) {
        return 1;
    }
    printf("Base de datos lista: %s\n", RUTA_BD);
    printf("Objetos creados:\n");
    if (mostrar_objetos(db) != 0) {
        db_cerrar(db);
        return 1;
    }

    db_cerrar(db);
    return 0;
}
