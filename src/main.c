#include <stdio.h>
#include "db.h"
#include "equipos.h"
#include "inventario.h"
#include "mantenimiento.h"
#include "movimientos.h"
#include "utils.h"

#define RUTA_BD "data/laboratorio.db"

static void en_construccion(const char *modulo) {
    printf("\n[%s] Este módulo todavía no está implementado.\n", modulo);
}

int main(void) {
    sqlite3 *db = NULL;
    long opcion = 0;

    utils_configurar_consola();

    if (db_abrir(&db, RUTA_BD) != 0) {
        return 1;
    }

    do {
        printf("\n===== LABORATORIO DE MECATRÓNICA =====\n"
               "1) Equipos\n"
               "2) Inventario\n"
               "3) Movimientos de inventario\n"
               "4) Mantenimiento\n"
               "5) Reportes\n"
               "0) Salir\n");
        if (!utils_leer_entero("Opción: ", 0, 5, &opcion)) {
            opcion = 0;   /* se acabó la entrada: salir */
        }
        switch (opcion) {
            case 1: equipos_menu(db);                break;
            case 2: inventario_menu(db);              break;
            case 3: movimientos_menu(db);            break;
            case 4: mantenimiento_menu(db);          break;
            case 5: en_construccion("Reportes");     break;
            default: break;
        }
    } while (opcion != 0);

    db_cerrar(db);
    printf("Hasta luego.\n");
    return 0;
}
