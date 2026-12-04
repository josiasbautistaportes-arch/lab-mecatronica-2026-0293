#ifndef UTILS_H
#define UTILS_H

#include <stddef.h>

/* Opciones para utils_leer_fecha (se pueden combinar con |) */
#define FECHA_OPCIONAL     1   /* Enter vacio = sin fecha (cadena vacia)     */
#define FECHA_HOY_DEFECTO  2   /* Enter vacio = la fecha de hoy              */
#define FECHA_NO_FUTURA    4   /* rechaza fechas posteriores a hoy           */

/* Deja la consola de Windows lista para mostrar tildes (UTF-8). */
void utils_configurar_consola(void);

/*
 * Muestra 'mensaje' y lee una linea en 'buf' (tamano 'n'), sin salto de
 * linea y sin espacios al inicio ni al final. Si la linea es demasiado
 * larga, avisa y vuelve a pedirla.
 * Devuelve 1 si se leyo algo, 0 si se acabo la entrada (fin de archivo).
 */
int utils_leer_linea(const char *mensaje, char *buf, size_t n);

/* Igual que utils_leer_linea; si 'obligatorio' es 1, repite hasta que no este vacio. */
int utils_leer_texto(const char *mensaje, char *buf, size_t n, int obligatorio);

/* Lee un entero entre minimo y maximo (ambos incluidos); repite hasta que sea valido. */
int utils_leer_entero(const char *mensaje, long minimo, long maximo, long *valor);

/*
 * Lee una fecha escrita como DD/MM/AAAA y la guarda en 'iso' como AAAA-MM-DD
 * (formato de la base de datos). 'iso' debe tener al menos 11 bytes.
 * Si la persona deja la respuesta vacia y se permitio (ver opciones),
 * 'iso' queda con cadena vacia (FECHA_OPCIONAL) o con la fecha de hoy.
 */
int utils_leer_fecha(const char *mensaje, int opciones, char *iso, size_t n);

/* Convierte AAAA-MM-DD a DD/MM/AAAA para mostrarla; si no hay fecha escribe "-". */
void utils_fecha_para_mostrar(const char *iso, char *salida, size_t n);

/*
 * Convierte un texto como "2.5" o "2,5" a milesimas (2500). Acepta solo numeros
 * positivos con hasta 3 decimales. Devuelve 1 si es valido, 0 si no.
 */
int utils_parsear_milesimas(const char *texto, long long *milesimas);

/*
 * Pide una cantidad y la devuelve en milesimas. Si 'solo_entero' es 1 exige un
 * numero entero; si 'permitir_cero' es 0 exige que sea mayor que cero.
 * Devuelve 0 si se acabo la entrada.
 */
int utils_leer_cantidad(const char *mensaje, int solo_entero, int permitir_cero,
                        long long *milesimas);

/* Escribe una cantidad en milesimas como texto: 2500 -> "2.5", 10000 -> "10". */
void utils_formatear_cantidad(long long milesimas, char *salida, size_t n);

/* Pregunta S/N. Devuelve 1 solo si responde S. */
int utils_confirmar(const char *mensaje);

#endif

