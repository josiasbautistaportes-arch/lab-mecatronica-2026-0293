#include <stdio.h>
#include "sqlite3.h"

int main(void) {
    sqlite3 *db = NULL;

    printf("SQLite version: %s\n", sqlite3_libversion());

    if (sqlite3_open(":memory:", &db) != SQLITE_OK) {
        fprintf(stderr, "No se pudo abrir la base: %s\n", sqlite3_errmsg(db));
        sqlite3_close(db);
        return 1;
    }

    printf("Base de datos en memoria abierta correctamente.\n");
    sqlite3_close(db);
    return 0;
}
