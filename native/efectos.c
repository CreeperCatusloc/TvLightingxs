#include "luces.h"
#include <math.h>
#include <string.h>

/* Ningun efecto parpadea fuerte: incluso a velocidad maxima los cambios de
 * brillo de toda la tira quedan por debajo de tres por segundo. */
static const double PI = 3.14159265358979323846;
static double fraccion(double x) { return x - floor(x); }
static double suave(double x) { x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
static double azar(unsigned n) { n = (n ^ 61u) ^ (n >> 16); n *= 9u; n ^= n >> 4; n *= 0x27d4eb2du; n ^= n >> 15; return (n & 0xffffffu) / 16777216.0; }
/* Ruido continuo de 0 a 1. */
static double ruido(double x, unsigned semilla) { double b = floor(x); unsigned n = (unsigned)(long)b * 7919u + semilla * 104729u; double a = azar(n), c = azar(n + 7919u); return a + (c - a) * suave(x - b); }
static void mezcla(const unsigned char c[][3], int n, double fase, double meseta, double out[3]) {
    double x = fraccion(fase) * n, f; int a = (int)x % n, b = (a + 1) % n, k;
    f = x - floor(x);
    f = suave((f - meseta / 2) / (1 - meseta));
    for (k = 0; k < 3; ++k) out[k] = c[a][k] + (c[b][k] - c[a][k]) * f;
}
static void tono(double h, double out[3]) {
    int k;
    for (k = 0; k < 3; ++k) { double d = fabs(fraccion(h + (3 - k) % 3 / 3.0) * 6 - 3) - 1; out[k] = 255 * (d < 0 ? 0 : d > 1 ? 1 : d); }
}
double luces_velocidad(int nivel) { static const double v[] = {.3, .6, 1, 1.6, 2.4}; return v[nivel < 1 ? 0 : nivel > 5 ? 4 : nivel - 1]; }

void luces_cuadro(int efecto, double t, const unsigned char c[][3], int n, double s[ZONAS][3]) {
    static const unsigned char blanco[1][3] = {{255, 200, 140}};
    int z, k;
    if (n < 1) { c = blanco; n = 1; }
    memset(s, 0, sizeof(double) * ZONAS * 3);
    for (z = 0; z < ZONAS; ++z) {
        double x = (double)z / ZONAS, nivel = 1;
        switch (efecto) {
        case FIJO: mezcla(c, n, x, .4, s[z]); break;
        case ARCOIRIS: tono(x - t / 9, s[z]); break;
        case OLA:
            mezcla(c, n, x * .5 - t / 12, .1, s[z]);
            nivel = .22 + .78 * pow(.5 + .5 * cos(2 * PI * (x * 1.5 - t / 3.2)), 1.6); break;
        case RESPIRACION: {
            double ciclo = t / 5.2, f = fraccion(ciclo); int i = (int)fmod(floor(ciclo), n);
            for (k = 0; k < 3; ++k) s[z][k] = c[i][k];
            nivel = .06 + .94 * pow(.5 - .5 * cos(2 * PI * f), 1.4); break; }
        case FUEGO: {
            double calor = .30 + .75 * ruido(t * 1.7 + z * 3.7, (unsigned)z) * (.55 + .45 * ruido(t * .6 + x * 3, 77));
            calor = calor > 1 ? 1 : calor;
            s[z][0] = 255 * suave(calor * 1.6); s[z][1] = 150 * pow(calor, 1.9); s[z][2] = 22 * pow(calor, 5); break; }
        case COMETA: {
            double viaje = t / 3.4, f = fraccion(viaje), i = floor(viaje), cabeza, atras; const unsigned char *color = c[(int)fmod(i, n)];
            int derecha = fmod(i, 2) < 1;
            cabeza = f * (ZONAS + 6) - 1; atras = derecha ? cabeza - z : cabeza - (ZONAS - 1 - z);
            nivel = atras < -1 ? 0 : atras < 0 ? 1 + atras : exp(-atras / 1.7);
            for (k = 0; k < 3; ++k) s[z][k] = color[k];
            nivel = .03 + .97 * nivel; break; }
        case DESTELLOS: {
            double turno = t / 2.6 + azar((unsigned)z * 31u + 5u) * 9, f = fraccion(turno); unsigned id = (unsigned)(long)floor(turno) * 131u + (unsigned)z * 17u;
            const unsigned char *color = c[(int)(azar(id) * n) % n];
            nivel = .10 + (azar(id + 9u) < .55 ? .90 * pow(sin(PI * f), 3) : 0);
            for (k = 0; k < 3; ++k) s[z][k] = color[k];
            break; }
        case AURORA:
            mezcla(c, n, .5 * x + .35 * sin(t / 7 + x * 2.1) + t / 38, .0, s[z]);
            nivel = .30 + .70 * ruido(x * 2.6 + t / 4.5, 5) * (.6 + .4 * ruido(x * 1.3 - t / 6, 9)) * 1.25; if (nivel > 1) nivel = 1; break;
        default: mezcla(c, n, t / (6.0 * n), .45, s[z]); break; /* TRANSICION */
        }
        for (k = 0; k < 3; ++k) { s[z][k] *= nivel; if (s[z][k] > 255) s[z][k] = 255; if (s[z][k] < 0) s[z][k] = 0; }
    }
}
