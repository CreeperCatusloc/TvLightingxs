#ifndef LUCES_H
#define LUCES_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Motor de la app: busca luces Govee en la red local (LAN Control), las prende
 * y apaga, y les envia efectos animados cuadro por cuadro. */
#define ZONAS 10
#define MAX_COLORES 6
enum { FIJO, ARCOIRIS, OLA, RESPIRACION, FUEGO, COMETA, DESTELLOS, AURORA, TRANSICION, EFECTOS };

/* Ordenes de la pantalla. Devuelve 0, o -1 si la orden no es valida:
 *   hola:<ipv4 recordada o vacio>,<ipv4 de la TV o vacio>   empezar a buscar
 *   efecto:<0-8>,<velocidad 1-5>,<brillo 10-100>[,rrggbb...]
 *   parar            quita el efecto y devuelve el color que habia
 *   energia:<0|1>    apaga o prende
 *   luz:<n>          usa otra de las luces encontradas
 *   buscar           busca de nuevo
 *   salir            suelta la luz y deja de usar la red */
int luces_orden(const char *orden);
/* Estado en JSON; colores es lo que muestra la tira, 10 x rrggbb. */
void luces_estado(char *salida, size_t capacidad);

/* Un cuadro del efecto, valores 0..255. t en segundos ya multiplicados por la
 * velocidad. Funcion pura: sirve igual para probarla. */
void luces_cuadro(int efecto, double t, const unsigned char colores[][3], int cantidad, double salida[ZONAS][3]);
double luces_velocidad(int nivel);
#ifdef __cplusplus
}
#endif
#endif
