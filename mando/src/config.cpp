#include <Preferences.h>
#include "config.h"
#include "protocol.h"

static Preferences prefs;

void config_cargar(config_t *c)
{
    prefs.begin("mando", true);
    c->t_kick = prefs.getUShort("t_kick", T_KICK_DEF_MS);
    c->nivel  = prefs.getUChar("nivel", 0);
    c->asist  = prefs.getUChar("asist", 0);
    prefs.end();

    // Por si la NVS trae valores fuera de rango
    c->t_kick = constrain(c->t_kick, T_KICK_MIN_MS, T_KICK_MAX_MS);
    if (c->nivel >= N_NIVELES) c->nivel = 0;
    c->asist = c->asist ? 1 : 0;
}

void config_guardar(const config_t *c)
{
    prefs.begin("mando", false);
    prefs.putUShort("t_kick", c->t_kick);
    prefs.putUChar("nivel", c->nivel);
    prefs.putUChar("asist", c->asist);
    prefs.end();
}
