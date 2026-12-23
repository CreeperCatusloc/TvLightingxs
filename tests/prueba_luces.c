/* Una luz Govee de mentira en 127.0.0.1 revisa todo lo que manda la app. */
#include "../native/luces.h"
#include <arpa/inet.h>
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
static pthread_mutex_t L = PTHREAD_MUTEX_INITIALIZER;
static _Atomic int muda, encendida = 1, modo, cuadros, malos, giros, restauro, fin; static _Atomic unsigned char ult[30];
static int b64(char c) { const char *d = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/", *p = strchr(d, c); return p && c ? (int)(p - d) : -1; }
static void *luz(void *n) {
    int fd = socket(AF_INET, SOCK_DGRAM, 0); struct sockaddr_in a = {0}, de; struct timeval t = {0, 100000}; char m[1024]; (void)n;
    a.sin_family = AF_INET; a.sin_port = htons(4003); inet_pton(AF_INET, "127.0.0.1", &a.sin_addr); assert(!bind(fd, (void *)&a, sizeof a));
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &t, sizeof t);
    while (!fin) {
        socklen_t l = sizeof de; ssize_t k = recvfrom(fd, m, sizeof m - 1, 0, (void *)&de, &l); char *p;
        if (k <= 0) continue;
        m[k] = 0; pthread_mutex_lock(&L);
        if (strstr(m, "devStatus") && !muda) {
            char r[256]; int q = snprintf(r, sizeof r, "{\"msg\":{\"cmd\":\"devStatus\",\"data\":{\"onOff\":%d,\"brightness\":80,\"color\":{\"r\":10,\"g\":200,\"b\":30},\"colorTemInKelvin\":0}}}", encendida);
            de.sin_port = htons(4002); sendto(fd, r, (size_t)q, 0, (void *)&de, sizeof de);
        } else if ((p = strstr(m, "\"value\":"))) { encendida = p[8] - '0'; ++giros; }
        else if (strstr(m, "colorwc")) restauro = !!strstr(m, "\"r\":10,\"g\":200,\"b\":30");
        else if ((p = strstr(m, "\"pt\":\""))) {
            unsigned char d[64], x = 0; int u = 0, i;
            for (p += 6; *p != '"'; p += 4) { int v = b64(p[0]) << 18 | b64(p[1]) << 12 | (p[2] == '=' ? 0 : b64(p[2]) << 6) | (p[3] == '=' ? 0 : b64(p[3])); d[u++] = (unsigned char)(v >> 16); if (p[2] != '=') d[u++] = (unsigned char)(v >> 8); if (p[3] != '=') d[u++] = (unsigned char)v; }
            for (i = 0; i < u; ++i) x ^= d[i];
            if (x || d[0] != 0xBB || (d[1] << 8 | d[2]) != u - 5) ++malos;
            else if (d[3] == 0xB1) modo = d[4];
            else if (d[3] == 0xB0 && d[5] == 10 && u == 37) { if (!modo) ++malos; for (i = 0; i < 30; ++i) ult[i] = d[6 + i]; ++cuadros; }
            else ++malos;
        }
        pthread_mutex_unlock(&L);
    }
    close(fd); return NULL;
}
static char e[400];
static int tiene(const char *t) { luces_estado(e, sizeof e); return !!strstr(e, t); }
#define ESPERA(c, s) do { int i_; for (i_ = 0; i_ < (s) * 20 && !(c); ++i_) usleep(50000); if (!(c)) { printf("FALLA linea %d: %s\n%s\n", __LINE__, #c, e); return 1; } } while (0)
int main(void) {
    static const char *mal[] = {"", "efecto:9,3,100", "efecto:1,0,100", "efecto:1,3,5", "efecto:1,3,100,xyz", "efecto:1,3,100,ff00", "efecto:1,3,100,FF0000", "efecto:0,1,100,111111,111111,111111,111111,111111,111111,111111", "energia:2", "luz:9", "hola:1.2.3,", "hola:", "hola:999999999999999999999,"};
    pthread_t h; unsigned i; int c, ocupado; struct sockaddr_in a = {0};
    for (i = 0; i < sizeof mal / sizeof *mal; ++i) if (!luces_orden(mal[i])) { printf("acepto %s\n", mal[i]); return 1; }
    pthread_create(&h, NULL, luz, NULL);
    assert(!luces_orden("hola:127.0.0.1,")); ESPERA(tiene("\"fase\":\"lista\",\"on\":1,\"corre\":0"), 6);
    usleep(500000); assert(!cuadros && !modo && !giros); /* abrir la app no cambia la luz */
    ESPERA(tiene("\"colores\":\"0ac81e0ac81e"), 3);
    for (i = 0; i < EFECTOS; ++i) { char o[64]; snprintf(o, sizeof o, "efecto:%u,3,100,ff0000,0000ff", i); assert(!luces_orden(o)); c = cuadros; usleep(1000000); if (cuadros - c < 12 || cuadros - c > 17) { printf("cuadros/s %d\n", cuadros - c); return 1; } }
    assert(!luces_orden("efecto:0,3,50,ff0000")); ESPERA(ult[0] >= 125 && ult[0] <= 129 && ult[1] < 3 && ult[27] >= 125, 4); /* brillo */
    assert(!luces_orden("energia:0")); ESPERA(!encendida && !modo, 2); c = cuadros; usleep(600000); assert(c == cuadros); ESPERA(tiene("\"on\":0"), 1);
    assert(!luces_orden("energia:1")); ESPERA(encendida && modo && cuadros > c + 5, 3); /* sigue el efecto */
    encendida = 0; ESPERA(tiene("\"on\":0"), 5); /* apagada desde otra app */ c = cuadros; usleep(600000); assert(c == cuadros);
    encendida = 1; ESPERA(cuadros > c, 5);
    restauro = 0; assert(!luces_orden("parar")); ESPERA(restauro && !modo, 2); c = cuadros; usleep(400000); assert(c == cuadros);
    assert(!luces_orden("efecto:1,5,100")); ESPERA(cuadros > c + 5, 2); restauro = 0;
    assert(!luces_orden("salir")); ESPERA(restauro && !modo && tiene("\"fase\":\"inicio\""), 1);
    /* Con el puerto 4002 ocupado por AirTizen: avisa, o sigue con la luz conocida. */
    ocupado = socket(AF_INET, SOCK_DGRAM, 0); a.sin_family = AF_INET; a.sin_port = htons(4002); assert(!bind(ocupado, (void *)&a, sizeof a));
    assert(!luces_orden("hola:,")); ESPERA(tiene("\"fase\":\"puerto\""), 3); assert(!luces_orden("salir")); ESPERA(tiene("inicio"), 5);
    c = cuadros; assert(!luces_orden("hola:127.0.0.1,") && !luces_orden("efecto:2,3,100,00ff00")); ESPERA(cuadros > c + 5 && tiene("\"ciego\":1"), 3);
    assert(!luces_orden("salir")); ESPERA(!modo && tiene("inicio"), 3); close(ocupado);
    /* La luz deja de responder y vuelve. */
    assert(!luces_orden("hola:127.0.0.1,")); ESPERA(tiene("lista"), 5); muda = 1; ESPERA(tiene("ninguna"), 25);
    muda = 0; assert(!luces_orden("buscar")); ESPERA(tiene("lista"), 6);
    assert(!luces_orden("salir")); ESPERA(tiene("inicio"), 3); fin = 1; pthread_join(h, NULL);
    if (malos) { printf("paquetes malos %d\n", malos); return 1; }
    printf("Motor de luces: todo bien (%d cuadros)\n", cuadros); return 0;
}
