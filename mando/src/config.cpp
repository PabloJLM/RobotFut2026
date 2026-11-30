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
    c->inv_x  = prefs.getUChar("inv_x", 0);
    c->inv_y  = prefs.getUChar("inv_y", 0);
    c->control = prefs.getUChar("control", CTRL_RELATIVO);
    prefs.end();

    // Por si la NVS trae valores fuera de rango
    c->t_kick = constrain(c->t_kick, T_KICK_MIN_MS, T_KICK_MENU_MAX);
    if (c->nivel >= N_NIVELES) c->nivel = 0;
    c->asist = c->asist ? 1 : 0;
    c->inv_x = c->inv_x ? 1 : 0;
    c->inv_y = c->inv_y ? 1 : 0;
    c->control = c->control ? CTRL_CANCHA : CTRL_RELATIVO;
}

void config_guardar(const config_t *c)
{
    prefs.begin("mando", false);
    prefs.putUShort("t_kick", c->t_kick);
    prefs.putUChar("nivel", c->nivel);
    prefs.putUChar("asist", c->asist);
    prefs.putUChar("inv_x", c->inv_x);
    prefs.putUChar("inv_y", c->inv_y);
    prefs.putUChar("control", c->control);
    prefs.end();
}
