#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#endif
#include "utils.h"

void utils_configurar_consola(void) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
}

/* Quita los espacios del inicio y del final de s (modifica s). */
static void recortar(char *s) {
    size_t inicio = 0;
    size_t fin = strlen(s);

    while (s[inicio] != '\0' && isspace((unsigned char)s[inicio])) {
        inicio++;
    }
    while (fin > inicio && isspace((unsigned char)s[fin - 1])) {
        fin--;
    }
    memmove(s, s + inicio, fin - inicio);
    s[fin - inicio] = '\0';
}

int utils_leer_linea(const char *mensaje, char *buf, size_t n) {
    for (;;) {
        printf("%s", mensaje);
        fflush(stdout);

        if (fgets(buf, (int)n, stdin) == NULL) {
            buf[0] = '\0';
            return 0;
        }
        if (strchr(buf, '\n') == NULL) {
            /* No cupo el salto de linea: o la linea mide justo lo maximo, o es mas larga. */
            int c = getchar();
            if (c != '\n' && c != EOF) {
                while (c != '\n' && c != EOF) {
                    c = getchar();
                }
                printf("Texto demasiado largo (máximo %zu caracteres).\n", n - 1);
                continue;
            }
        }
        recortar(buf);
        return 1;
    }
}

int utils_leer_texto(const char *mensaje, char *buf, size_t n, int obligatorio) {
    for (;;) {
        if (!utils_leer_linea(mensaje, buf, n)) {
            return 0;
        }
        if (buf[0] != '\0' || !obligatorio) {
            return 1;
        }
        printf("Este dato es obligatorio.\n");
    }
}

int utils_leer_entero(const char *mensaje, long minimo, long maximo, long *valor) {
    char buf[64];

    for (;;) {
        char *fin = NULL;
        long v;

        if (!utils_leer_linea(mensaje, buf, sizeof buf)) {
            return 0;
        }
        errno = 0;
        v = strtol(buf, &fin, 10);
        if (buf[0] == '\0' || *fin != '\0' || errno == ERANGE || v < minimo || v > maximo) {
            printf("Ingresa un número entero entre %ld y %ld.\n", minimo, maximo);
            continue;
        }
        *valor = v;
        return 1;
    }
}

/* ---------- fechas ---------- */

static int es_bisiesto(int anio) {
    return (anio % 4 == 0 && anio % 100 != 0) || anio % 400 == 0;
}

static int dias_del_mes(int anio, int mes) {
    static const int dias[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    if (mes == 2 && es_bisiesto(anio)) {
        return 29;
    }
    return dias[mes - 1];
}

/* Lee un numero (solo digitos) y avanza el puntero. Devuelve 0 si no hay digitos. */
static int leer_numero(const char **p, int *valor) {
    char *fin = NULL;
    long v;

    if (!isdigit((unsigned char)**p)) {
        return 0;
    }
    v = strtol(*p, &fin, 10);
    if (v > 9999) {
        return 0;
    }
    *valor = (int)v;
    *p = fin;
    return 1;
}

/* Acepta DD/MM/AAAA (con o sin ceros a la izquierda) y comprueba que la fecha exista. */
static int parsear_fecha(const char *texto, int *dia, int *mes, int *anio) {
    const char *p = texto;

    if (!leer_numero(&p, dia) || *p++ != '/') {
        return 0;
    }
    if (!leer_numero(&p, mes) || *p++ != '/') {
        return 0;
    }
    if (!leer_numero(&p, anio) || *p != '\0') {
        return 0;
    }
    if (*anio < 1900 || *anio > 2100 || *mes < 1 || *mes > 12) {
        return 0;
    }
    return *dia >= 1 && *dia <= dias_del_mes(*anio, *mes);
}

static void fecha_de_hoy(int *dia, int *mes, int *anio) {
    time_t ahora = time(NULL);
    struct tm *local = localtime(&ahora);

    if (local == NULL) {
        *dia = 1;
        *mes = 1;
        *anio = 1970;
        return;
    }
    *dia = local->tm_mday;
    *mes = local->tm_mon + 1;
    *anio = local->tm_year + 1900;
}

int utils_leer_fecha(const char *mensaje, int opciones, char *iso, size_t n) {
    char buf[32];
    int d, m, a;
    int hd, hm, ha;

    fecha_de_hoy(&hd, &hm, &ha);

    for (;;) {
        if (!utils_leer_linea(mensaje, buf, sizeof buf)) {
            return 0;
        }
        if (buf[0] == '\0') {
            if (opciones & FECHA_OPCIONAL) {
                iso[0] = '\0';
                return 1;
            }
            if (opciones & FECHA_HOY_DEFECTO) {
                d = hd;
                m = hm;
                a = ha;
                break;
            }
            printf("Este dato es obligatorio.\n");
            continue;
        }
        if (!parsear_fecha(buf, &d, &m, &a)) {
            printf("Fecha no válida. Usa el formato DD/MM/AAAA (por ejemplo 05/12/2026).\n");
            continue;
        }
        if ((opciones & FECHA_NO_FUTURA) &&
            (a > ha || (a == ha && (m > hm || (m == hm && d > hd))))) {
            printf("La fecha no puede ser futura.\n");
            continue;
        }
        break;
    }
    snprintf(iso, n, "%04d-%02d-%02d", a, m, d);
    return 1;
}

void utils_fecha_para_mostrar(const char *iso, char *salida, size_t n) {
    int a, m, d;

    if (iso != NULL && sscanf(iso, "%d-%d-%d", &a, &m, &d) == 3) {
        snprintf(salida, n, "%02d/%02d/%04d", d, m, a);
    } else {
        snprintf(salida, n, "-");
    }
}

/* ---------- cantidades (enteros en milesimas) ---------- */

int utils_parsear_milesimas(const char *texto, long long *milesimas) {
    const char *p = texto;
    long long entera = 0;
    long long fraccion = 0;
    int digitos = 0;
    int decimales = 0;

    if (!isdigit((unsigned char)*p)) {
        return 0;                          /* vacio, signo o punto inicial */
    }
    while (isdigit((unsigned char)*p)) {
        if (++digitos > 9) {
            return 0;                      /* evita desbordamiento */
        }
        entera = entera * 10 + (*p - '0');
        p++;
    }
    if (*p == '.' || *p == ',') {
        p++;
        if (!isdigit((unsigned char)*p)) {
            return 0;                      /* "2." no es valido */
        }
        while (isdigit((unsigned char)*p)) {
            if (++decimales > 3) {
                return 0;                  /* maximo 3 decimales */
            }
            fraccion = fraccion * 10 + (*p - '0');
            p++;
        }
    }
    if (*p != '\0') {
        return 0;
    }
    while (decimales < 3) {
        fraccion *= 10;
        decimales++;
    }
    *milesimas = entera * 1000 + fraccion;
    return 1;
}

int utils_leer_cantidad(const char *mensaje, int solo_entero, int permitir_cero,
                        long long *milesimas) {
    char buf[32];

    for (;;) {
        long long v;

        if (!utils_leer_linea(mensaje, buf, sizeof buf)) {
            return 0;
        }
        if (!utils_parsear_milesimas(buf, &v)) {
            printf("Cantidad no válida. Usa un número positivo con hasta 3 decimales (por ejemplo 2.5).\n");
            continue;
        }
        if (solo_entero && v % 1000 != 0) {
            printf("Esta unidad solo admite cantidades enteras.\n");
            continue;
        }
        if (!permitir_cero && v == 0) {
            printf("La cantidad debe ser mayor que cero.\n");
            continue;
        }
        *milesimas = v;
        return 1;
    }
}

void utils_formatear_cantidad(long long milesimas, char *salida, size_t n) {
    long long entera = milesimas / 1000;
    int fraccion = (int)(milesimas % 1000);

    if (fraccion == 0) {
        snprintf(salida, n, "%lld", entera);
    } else if (fraccion % 100 == 0) {
        snprintf(salida, n, "%lld.%d", entera, fraccion / 100);
    } else if (fraccion % 10 == 0) {
        snprintf(salida, n, "%lld.%02d", entera, fraccion / 10);
    } else {
        snprintf(salida, n, "%lld.%03d", entera, fraccion);
    }
}

int utils_confirmar(const char *mensaje) {
    char buf[16];

    for (;;) {
        if (!utils_leer_linea(mensaje, buf, sizeof buf)) {
            return 0;
        }
        if (strcmp(buf, "s") == 0 || strcmp(buf, "S") == 0) {
            return 1;
        }
        if (strcmp(buf, "n") == 0 || strcmp(buf, "N") == 0) {
            return 0;
        }
        printf("Responde S o N.\n");
    }
}
