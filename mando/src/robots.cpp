#include <Preferences.h>
#include <string.h>
#include "robots.h"

static Preferences prefs;
static uint8_t macs[N_ROBOTS][6];
static uint8_t n = 0;
static int8_t  activo = -1;

static void guardar()
{
    prefs.begin("robots", false);
    prefs.putBytes("macs", macs, sizeof(macs));
    prefs.putUChar("n", n);
    prefs.putChar("act", activo);
    prefs.end();
}

void robots_cargar()
{
    prefs.begin("robots", true);
    n = prefs.getUChar("n", 0);
    activo = prefs.getChar("act", -1);
    if (n > N_ROBOTS || prefs.getBytes("macs", macs, sizeof(macs)) != sizeof(macs)) {
        n = 0;
    }
    prefs.end();

    if (n == 0) activo = -1;
    else if (activo < 0 || activo >= n) activo = 0;
}

uint8_t robots_n()
{
    return n;
}

const uint8_t *robots_mac(uint8_t i)
{
    return macs[i];
}

int8_t robots_activo()
{
    return activo;
}

void robots_set_activo(uint8_t i)
{
    if (i >= n) return;
    activo = i;
    guardar();
}

uint8_t robots_agregar(const uint8_t *mac)
{
    for (uint8_t i = 0; i < n; i++) {
        if (memcmp(macs[i], mac, 6) == 0) {
            robots_set_activo(i);
            return i;
        }
    }
    uint8_t slot;
    if (n < N_ROBOTS) slot = n++;
    else slot = (activo == 0) ? 1 : 0;
    memcpy(macs[slot], mac, 6);
    activo = slot;
    guardar();
    return slot;
}
