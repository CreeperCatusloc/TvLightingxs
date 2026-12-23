#include "luces.h"
#include <arpa/inet.h>
#include <errno.h>
#include <math.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#ifndef GRUPO
#define GRUPO "239.255.255.250"
#endif
#define P_BUSCAR 4001
#define P_RESPUESTA 4002
#define P_LUZ 4003
#define MAX_LUCES 8
#define CUADRO_MS 66
#define PREGUNTA "{\"msg\":{\"cmd\":\"devStatus\",\"data\":{}}}"

typedef struct { struct in_addr ip; char modelo[16]; } luz_t;
typedef struct { int visto, on, r, g, b, kelvin; } estado_t;
typedef struct { int efecto, velocidad, brillo, cantidad; unsigned char colores[MAX_COLORES][3]; } efecto_t;

static pthread_mutex_t g_llave = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_aviso = PTHREAD_COND_INITIALIZER;
/* Lo pedido por la pantalla. */
static int g_hilo, g_activa, g_corre, g_energia = -1, g_elegida, g_rebuscar;
static efecto_t g_efecto;
static struct in_addr g_recordada, g_propia;
/* Lo que se muestra. */
static luz_t g_luces[MAX_LUCES];
static int g_cuantas, g_on, g_ciego;
static const char *g_fase = "inicio";
static unsigned char g_vista[ZONAS][3];

static void *trabajo(void *nada);

static int leer_ip(const char *texto, size_t largo, struct in_addr *ip) {
    char copia[16];
    ip->s_addr = 0;
    if (!largo) return 0;
    if (largo > 15) return -1;
    memcpy(copia, texto, largo); copia[largo] = 0;
    return inet_pton(AF_INET, copia, ip) == 1 ? 0 : -1;
}
static int leer_efecto(const char *s, efecto_t *e) {
    int usado = 0;
    memset(e, 0, sizeof(*e));
    if (sscanf(s, "%1d,%1d,%3d%n", &e->efecto, &e->velocidad, &e->brillo, &usado) != 3 || e->efecto < 0 || e->efecto >= EFECTOS ||
        e->velocidad < 1 || e->velocidad > 5 || e->brillo < 10 || e->brillo > 100) return -1;
    for (s += usado; *s; s += 7) {
        unsigned r, g, b; int i;
        if (*s != ',' || e->cantidad == MAX_COLORES) return -1;
        for (i = 1; i < 7; ++i) if (!((s[i] >= '0' && s[i] <= '9') || (s[i] >= 'a' && s[i] <= 'f'))) return -1;
        if (sscanf(s + 1, "%2x%2x%2x", &r, &g, &b) != 3) return -1;
        e->colores[e->cantidad][0] = (unsigned char)r; e->colores[e->cantidad][1] = (unsigned char)g; e->colores[e->cantidad++][2] = (unsigned char)b;
    }
    return 0;
}
int luces_orden(const char *o) {
    int bien = 0; efecto_t e;
    if (!o) return -1;
    pthread_mutex_lock(&g_llave);
    if (!strncmp(o, "hola:", 5)) {
        const char *coma = strchr(o + 5, ','); struct in_addr a, b;
        if (coma && !leer_ip(o + 5, (size_t)(coma - o - 5), &a) && !leer_ip(coma + 1, strlen(coma + 1), &b)) {
            g_recordada = a; g_propia = b; g_activa = bien = 1;
            g_fase = "buscando"; g_rebuscar = 1; /* al volver de otra app, la conexion de antes ya no sirve */
            if (!g_hilo) { pthread_t h; if (!pthread_create(&h, NULL, trabajo, NULL)) { pthread_detach(h); g_hilo = 1; } else g_activa = bien = 0; }
        }
    }
    else if (!strncmp(o, "efecto:", 7) && !leer_efecto(o + 7, &e)) { g_efecto = e; g_corre = bien = 1; }
    else if (!strcmp(o, "parar")) { g_corre = 0; bien = 1; }
    else if (!strcmp(o, "energia:0") || !strcmp(o, "energia:1")) { g_energia = o[8] - '0'; bien = 1; }
    else if (!strncmp(o, "luz:", 4) && o[4] >= '0' && o[4] < '0' + MAX_LUCES && !o[5]) { g_elegida = o[4] - '0'; bien = 1; }
    else if (!strcmp(o, "buscar")) g_rebuscar = bien = 1;
    else if (!strcmp(o, "salir")) { g_activa = g_corre = 0; g_energia = -1; bien = 1; }
    pthread_cond_broadcast(&g_aviso);
    pthread_mutex_unlock(&g_llave);
    return bien ? 0 : -1;
}
void luces_estado(char *s, size_t n) {
    char vista[ZONAS * 6 + 1], ip[INET_ADDRSTRLEN] = ""; int i, k;
    pthread_mutex_lock(&g_llave);
    for (i = 0; i < ZONAS; ++i) snprintf(vista + i * 6, 7, "%02x%02x%02x", g_vista[i][0], g_vista[i][1], g_vista[i][2]);
    k = g_elegida < g_cuantas ? g_elegida : 0;
    if (g_cuantas) inet_ntop(AF_INET, &g_luces[k].ip, ip, sizeof(ip));
    snprintf(s, n, "{\"fase\":\"%s\",\"on\":%d,\"corre\":%d,\"ciego\":%d,\"luces\":%d,\"luz\":%d,\"modelo\":\"%s\",\"ip\":\"%s\",\"colores\":\"%s\"}",
             g_fase, g_on, g_corre, g_ciego, g_cuantas, k, g_cuantas ? g_luces[k].modelo : "", ip, vista);
    pthread_mutex_unlock(&g_llave);
}

/* ---- mensajes de la red ---- */
static double ahora(void) { struct timeval t; gettimeofday(&t, NULL); return t.tv_sec + t.tv_usec / 1e6; }
static void enviar(int fd, struct in_addr ip, int puerto, const char *texto) {
    struct sockaddr_in a;
    memset(&a, 0, sizeof(a)); a.sin_family = AF_INET; a.sin_port = htons((unsigned short)puerto); a.sin_addr = ip;
    (void)sendto(fd, texto, strlen(texto), 0, (struct sockaddr *)&a, sizeof(a));
}
/* BB, largo, comando, datos y XOR de todo; va en base64 dentro de "razer". */
static void enviar_zonas(int fd, struct in_addr ip, int comando, const unsigned char *datos, size_t largo) {
    static const char d[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    unsigned char b[8 + 2 + ZONAS * 3], x = 0; char texto[160]; size_t n = 0, i, u;
    b[n++] = 0xBB; b[n++] = (unsigned char)(largo >> 8); b[n++] = (unsigned char)largo; b[n++] = (unsigned char)comando;
    memcpy(b + n, datos, largo); n += largo;
    for (i = 0; i < n; ++i) x ^= b[i];
    b[n++] = x;
    u = (size_t)snprintf(texto, sizeof(texto), "{\"msg\":{\"cmd\":\"razer\",\"data\":{\"pt\":\"");
    for (i = 0; i < n; i += 3) {
        uint32_t v = (uint32_t)b[i] << 16 | (i + 1 < n ? (uint32_t)b[i + 1] << 8 : 0) | (i + 2 < n ? b[i + 2] : 0);
        texto[u++] = d[v >> 18 & 63]; texto[u++] = d[v >> 12 & 63]; texto[u++] = i + 1 < n ? d[v >> 6 & 63] : '='; texto[u++] = i + 2 < n ? d[v & 63] : '=';
    }
    snprintf(texto + u, sizeof(texto) - u, "\"}}}");
    enviar(fd, ip, P_LUZ, texto);
}
static void modo_zonas(int fd, struct in_addr ip, int on) {
    unsigned char v = (unsigned char)on;
    enviar_zonas(fd, ip, 0xB1, &v, 1); usleep(40000); enviar_zonas(fd, ip, 0xB1, &v, 1); /* UDP puede perder uno */
}
static int entero(const char *json, const char *clave, int si_falta) {
    const char *p = strstr(json, clave);
    if (!p) return si_falta;
    p += strlen(clave); while (*p == ' ' || *p == ':') ++p;
    return *p >= '0' && *p <= '9' ? atoi(p) : si_falta;
}
/* 1: respuesta de busqueda, 2: estado, 0: nada a tiempo. */
static int recibir(int fd, int ms, struct in_addr *de, char modelo[16], estado_t *e) {
    char m[1024]; fd_set f; struct timeval t; struct sockaddr_in a; socklen_t l = sizeof(a); ssize_t n; const char *p;
    t.tv_sec = ms / 1000; t.tv_usec = ms % 1000 * 1000;
    FD_ZERO(&f); FD_SET(fd, &f);
    if (select(fd + 1, &f, NULL, NULL, &t) <= 0) return 0;
    n = recvfrom(fd, m, sizeof(m) - 1, 0, (struct sockaddr *)&a, &l);
    if (n <= 0) return 0;
    m[n] = 0; *de = a.sin_addr;
    if (strstr(m, "\"devStatus\"")) {
        const char *c = strstr(m, "\"color\"");
        e->visto = 1; e->on = entero(m, "\"onOff\"", 1); e->kelvin = entero(m, "\"colorTemInKelvin\"", 0);
        e->r = c ? entero(c, "\"r\"", 0) : 0; e->g = c ? entero(c, "\"g\"", 0) : 0; e->b = c ? entero(c, "\"b\"", 0) : 0;
        return 2;
    }
    if (strstr(m, "\"scan\"") && (p = strstr(m, "\"sku\"")) && (p = strchr(p + 5, '"'))) {
        size_t i = 0;
        for (; i < 15 && ((p[i + 1] >= '0' && p[i + 1] <= '9') || (p[i + 1] >= 'A' && p[i + 1] <= 'Z')); ++i) modelo[i] = p[i + 1];
        modelo[i] = 0; return 1;
    }
    return 0;
}
static void anotar(struct in_addr ip, const char *modelo) {
    int i;
    pthread_mutex_lock(&g_llave);
    for (i = 0; i < g_cuantas && g_luces[i].ip.s_addr != ip.s_addr; ++i) {}
    if (i < MAX_LUCES) {
        if (i == g_cuantas) {
            for (; i > 0 && ntohl(g_luces[i - 1].ip.s_addr) > ntohl(ip.s_addr); --i) g_luces[i] = g_luces[i - 1];
            ++g_cuantas; g_luces[i].ip = ip; g_luces[i].modelo[0] = 0;
        }
        if (modelo[0]) snprintf(g_luces[i].modelo, sizeof(g_luces[i].modelo), "%s", modelo);
    }
    pthread_mutex_unlock(&g_llave);
}
static void fase(const char *f) { pthread_mutex_lock(&g_llave); g_fase = f; pthread_mutex_unlock(&g_llave); }
/* Falso tambien cuando hay que empezar de nuevo. */
static int activa(void) { int v; pthread_mutex_lock(&g_llave); v = g_activa && !g_rebuscar; pthread_mutex_unlock(&g_llave); return v; }

/* Busqueda normal y, si nadie responde, pregunta a cada direccion de la red:
 * algunos routers no pasan la busqueda del cable al Wi-Fi. */
static int buscar(int fd) {
    struct in_addr grupo, de, conocida, propia; char modelo[16] = ""; estado_t e; int vuelta, cuantas = 0; double fin;
    memset(&e, 0, sizeof(e)); inet_pton(AF_INET, GRUPO, &grupo);
    pthread_mutex_lock(&g_llave); conocida = g_recordada; propia = g_propia; pthread_mutex_unlock(&g_llave);
    for (vuelta = 0; vuelta < 3 && !cuantas && activa(); ++vuelta) {
        if (conocida.s_addr) enviar(fd, conocida, P_LUZ, PREGUNTA);
        if (vuelta < 2) enviar(fd, grupo, P_BUSCAR, "{\"msg\":{\"cmd\":\"scan\",\"data\":{\"account_topic\":\"reserve\"}}}");
        else if (propia.s_addr) {
            uint32_t base = ntohl(propia.s_addr) & 0xffffff00u, h;
            for (h = 1; h < 255; ++h) { struct in_addr a; a.s_addr = htonl(base | h); if (a.s_addr != propia.s_addr) enviar(fd, a, P_LUZ, PREGUNTA); if (h % 32 == 0) usleep(20000); }
        }
        for (fin = ahora() + 1.2; ahora() < fin; ) {
            int que = recibir(fd, 200, &de, modelo, &e);
            if (que == 1) anotar(de, modelo); else if (que == 2) anotar(de, "");
            if (que && fin > ahora() + .5) fin = ahora() + .5; /* las demas contestan casi a la vez */
        }
        pthread_mutex_lock(&g_llave); cuantas = g_cuantas; pthread_mutex_unlock(&g_llave);
    }
    return cuantas;
}
static void devolver(int fd, struct in_addr ip, const estado_t *e) {
    char m[160];
    const unsigned char no = 0; int i, color = e->kelvin || e->r || e->g || e->b;
    snprintf(m, sizeof(m), "{\"msg\":{\"cmd\":\"colorwc\",\"data\":{\"color\":{\"r\":%d,\"g\":%d,\"b\":%d},\"colorTemInKelvin\":%d}}}", e->r, e->g, e->b, e->kelvin);
    /* Dos veces: UDP puede perder una, y la TV puede congelar la app enseguida. */
    for (i = 0; i < 2; ++i) {
        enviar_zonas(fd, ip, 0xB1, &no, 1); usleep(i ? 100000 : 40000);
        if (color) enviar(fd, ip, P_LUZ, m);
    }
}
/* Atiende una luz hasta que se pierda, se cambie por otra o se salga. */
static void atender(int fd, int ciego) {
    estado_t antes, visto; struct in_addr ip, de; char modelo[16] = ""; double zona[ZONAS][3], t = 0, ultimo, pregunto = 0, oido, orden_en = 0;
    int elegida, i, k, zonas = 0, on = 1;
    pthread_mutex_lock(&g_llave); elegida = g_elegida; ip = g_luces[elegida < g_cuantas ? elegida : 0].ip; pthread_mutex_unlock(&g_llave);
    memset(&antes, 0, sizeof(antes)); memset(&visto, 0, sizeof(visto)); memset(zona, 0, sizeof(zona));
    for (i = 0; i < 4 && !visto.visto && !ciego; ++i) {
        estado_t e; memset(&e, 0, sizeof(e)); enviar(fd, ip, P_LUZ, PREGUNTA);
        while (!visto.visto && recibir(fd, 400, &de, modelo, &e)) if (e.visto && de.s_addr == ip.s_addr) visto = e;
    }
    if (!visto.visto && !ciego) { pthread_mutex_lock(&g_llave); g_cuantas = 0; pthread_mutex_unlock(&g_llave); return; }
    if (visto.visto) { antes = visto; on = visto.on; }
    ultimo = oido = ahora();
    for (;;) {
        double t0 = ahora(), dt = t0 - ultimo, paso; int corre, energia, seguir; efecto_t e; unsigned char datos[2 + ZONAS * 3];
        ultimo = t0; if (dt < 0 || dt > 1) dt = CUADRO_MS / 1000.0;
        pthread_mutex_lock(&g_llave);
        seguir = g_activa && !g_rebuscar && g_elegida == elegida; corre = g_corre; energia = g_energia; g_energia = -1; e = g_efecto;
        pthread_mutex_unlock(&g_llave);
        if (!seguir) break;
        if (energia >= 0) {
            if (!energia && zonas) { modo_zonas(fd, ip, 0); zonas = 0; }
            for (i = 0; i < 2; ++i) { enviar(fd, ip, P_LUZ, energia ? "{\"msg\":{\"cmd\":\"turn\",\"data\":{\"value\":1}}}" : "{\"msg\":{\"cmd\":\"turn\",\"data\":{\"value\":0}}}"); usleep(50000); }
            on = energia; orden_en = ahora();
        }
        if (!ciego && (t0 - pregunto > 2.5 || t0 < pregunto)) { pregunto = t0; enviar(fd, ip, P_LUZ, PREGUNTA); }
        paso = 1 - exp(-dt / .25);
        if (corre && on) {
            double quiere[ZONAS][3];
            if (!zonas) { modo_zonas(fd, ip, 1); zonas = 1; }
            t += dt * luces_velocidad(e.velocidad);
            luces_cuadro(e.efecto, t, (const unsigned char (*)[3])e.colores, e.cantidad, quiere);
            datos[0] = 0; datos[1] = ZONAS;
            for (i = 0; i < ZONAS; ++i) for (k = 0; k < 3; ++k) {
                zona[i][k] += (quiere[i][k] * e.brillo / 100 - zona[i][k]) * paso;
                datos[2 + i * 3 + k] = (unsigned char)(zona[i][k] + .5);
            }
            enviar_zonas(fd, ip, 0xB0, datos, sizeof(datos));
        } else {
            if (zonas) { if (on) devolver(fd, ip, &antes); zonas = 0; orden_en = ahora(); }
            for (i = 0; i < ZONAS; ++i) {
                double fijo[3]; fijo[0] = antes.r; fijo[1] = antes.g; fijo[2] = antes.b;
                if (antes.kelvin || !(antes.r || antes.g || antes.b)) { fijo[0] = 255; fijo[1] = 205; fijo[2] = 150; }
                for (k = 0; k < 3; ++k) { zona[i][k] += ((on ? fijo[k] : 0) - zona[i][k]) * paso; datos[2 + i * 3 + k] = (unsigned char)(zona[i][k] + .5); }
            }
        }
        pthread_mutex_lock(&g_llave); memcpy(g_vista, datos + 2, sizeof(g_vista)); g_on = on; g_ciego = ciego; g_fase = "lista"; pthread_mutex_unlock(&g_llave);
        for (;;) {
            int falta = CUADRO_MS - (int)((ahora() - t0) * 1000), que; estado_t v;
            if (falta <= 0 || falta > CUADRO_MS) break;
            memset(&v, 0, sizeof(v)); que = recibir(fd, falta, &de, modelo, &v);
            if (que == 1) anotar(de, modelo);
            if (que != 2 || de.s_addr != ip.s_addr) continue;
            oido = ahora();
            /* La luz tarda en aplicar una orden: su estado viejo no la deshace. */
            if (oido - orden_en < 1.5 && oido >= orden_en) continue;
            if (zonas && !v.on) zonas = 0;
            on = v.on;
            if (!zonas) antes = v; /* color puesto desde otra app */
        }
        if (!ciego && ahora() - oido > 12) { pthread_mutex_lock(&g_llave); g_cuantas = 0; pthread_mutex_unlock(&g_llave); return; }
    }
    if (zonas && on) devolver(fd, ip, &antes);
}
static int abrir(int puerto) {
    struct sockaddr_in a; unsigned int ttl = 2; int si = 1, fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return -1;
    /* Compartido con AirTizen: las respuestas le llegan a la ultima que lo abre,
     * aunque la TV haya congelado a la otra sin dejarla cerrar. */
    (void)setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &si, sizeof(si));
    memset(&a, 0, sizeof(a)); a.sin_family = AF_INET; a.sin_port = htons((unsigned short)puerto); a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(fd, (struct sockaddr *)&a, sizeof(a))) { close(fd); return -1; }
    (void)setsockopt(fd, IPPROTO_IP, IP_MULTICAST_TTL, &ttl, sizeof(ttl));
    return fd;
}
static void *trabajo(void *nada) {
    (void)nada;
    for (;;) {
        int fd, ciego = 0, cuantas, i; struct in_addr conocida;
        pthread_mutex_lock(&g_llave);
        while (!g_activa) { g_fase = "inicio"; pthread_cond_wait(&g_aviso, &g_llave); }
        g_fase = "buscando"; g_cuantas = 0; g_rebuscar = 0; conocida = g_recordada;
        pthread_mutex_unlock(&g_llave);
        fd = abrir(P_RESPUESTA);
        if (fd < 0) {
            /* Otra app tiene el puerto de respuestas: con una luz ya conocida
             * se le puede mandar todo igual, solo que sin saber su estado. */
            if (!conocida.s_addr || (fd = abrir(0)) < 0) { fase("puerto"); for (i = 0; i < 20 && activa(); ++i) usleep(150000); continue; }
            ciego = 1; anotar(conocida, "");
        }
        cuantas = ciego ? 1 : buscar(fd);
        if (cuantas) atender(fd, ciego);
        else if (activa()) {
            fase("ninguna");
            for (i = 0; i < 40 && activa(); ++i) usleep(200000);
        }
        close(fd); /* deja libre el puerto para otras apps */
    }
    return NULL;
}
