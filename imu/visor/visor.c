// Visor de depuracion de la IMU por el USB del ST-Link (USART2 de la L432KC).
// Uso   visor COM5
// Teclas   C calibra (manda 0x43), ESC sale.
//
// Ejes. El robot usa X adelante, Y izquierda, Z arriba, yaw positivo antihorario.
// raylib usa Y arriba, asi que robot X va a X, robot Z va a Y y robot Y va a -Z.
// Inclinacion estimada solo con ax y ay en reposo, la trama no trae roll ni pitch.
#include <math.h>
#include <stdio.h>
#include "raylib.h"
#include "rlgl.h"
#include "serie.h"
#include "trama.h"

#define ANCHO      1100
#define ALTO       700
#define N_HIST     500          // 5 s de tramas a 100 Hz
#define RAD_A_GRAD 57.29578f

static float hist_gz[N_HIST], hist_yaw[N_HIST];
static int   i_hist = 0;

static float asin_seguro(float v)
{
    if (v > 1.0f) v = 1.0f;
    if (v < -1.0f) v = -1.0f;
    return asinf(v) * RAD_A_GRAD;
}

// Grafica de una serie circular dentro de un rectangulo, escala de -esc a +esc
static void graficar(float *h, int x, int y, int w, int alto, float esc, Color c, const char *nombre)
{
    DrawRectangleLines(x, y, w, alto, GRAY);
    DrawLine(x, y + alto / 2, x + w, y + alto / 2, DARKGRAY);
    for (int k = 1; k < N_HIST; k++) {
        int a = (i_hist + k - 1) % N_HIST;
        int b = (i_hist + k) % N_HIST;
        float ya = y + alto / 2 - h[a] / esc * (alto / 2);
        float yb = y + alto / 2 - h[b] / esc * (alto / 2);
        DrawLine(x + (k - 1) * w / N_HIST, (int)ya, x + k * w / N_HIST, (int)yb, c);
    }
    DrawText(nombre, x + 4, y + 4, 16, c);
}

int main(int argc, char **argv)
{
    const char *puerto = (argc > 1) ? argv[1] : "COM3";

    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(ANCHO, ALTO, "Visor IMU robofut");
    SetTargetFPS(60);

    Camera3D cam = {0};
    cam.position = (Vector3){ 35.0f, 30.0f, 35.0f };
    cam.target   = (Vector3){ 0.0f, 0.0f, 0.0f };
    cam.up       = (Vector3){ 0.0f, 1.0f, 0.0f };
    cam.fovy     = 45.0f;
    cam.projection = CAMERA_PERSPECTIVE;

    parser_t p = {0};
    trama_t  t = {0};
    uint8_t  rx[4096];
    double   t_reintento = -10.0, t_ultima = -10.0, t_seg = 0.0;
    uint32_t ok_seg = 0, tramas_s = 0;
    int      hay_trama = 0;

    while (!WindowShouldClose()) {
        double ahora = GetTime();

        // Abre o reabre el puerto cada segundo
        if (!serie_abierto() && ahora - t_reintento > 1.0) {
            t_reintento = ahora;
            serie_abrir(puerto);
        }

        // Lee todo lo disponible
        int n;
        while ((n = serie_leer(rx, sizeof rx)) > 0) {
            for (int i = 0; i < n; i++) {
                if (trama_byte(&p, rx[i], &t)) {
                    hay_trama = 1;
                    t_ultima = ahora;
                    hist_gz[i_hist]  = t.gz / 10.0f;
                    hist_yaw[i_hist] = t.yaw / 100.0f;
                    i_hist = (i_hist + 1) % N_HIST;
                }
            }
        }

        // Tramas por segundo
        if (ahora - t_seg >= 1.0) {
            tramas_s = p.ok - ok_seg;
            ok_seg = p.ok;
            t_seg = ahora;
        }

        if (IsKeyPressed(KEY_C)) {
            uint8_t c = 0x43;
            serie_escribir(&c, 1);
        }

        float yaw   = t.yaw / 100.0f;
        float roll  = asin_seguro(t.ay / 1000.0f);    // ay = g sin(roll)
        float pitch = asin_seguro(-t.ax / 1000.0f);   // ax = -g sin(pitch), nariz abajo positivo

        BeginDrawing();
        ClearBackground((Color){ 24, 24, 28, 255 });

        BeginMode3D(cam);
        DrawGrid(20, 5.0f);
        DrawLine3D((Vector3){0, 0, 0}, (Vector3){25, 0, 0}, RED);     // X del mundo
        DrawLine3D((Vector3){0, 0, 0}, (Vector3){0, 0, -25}, GREEN);  // Y del mundo
        DrawLine3D((Vector3){0, 0, 0}, (Vector3){0, 25, 0}, BLUE);    // Z del mundo

        rlPushMatrix();
            rlRotatef(yaw, 0, 1, 0);       // yaw sobre Z del robot
            rlRotatef(pitch, 0, 0, -1);    // pitch sobre Y del robot
            rlRotatef(roll, 1, 0, 0);      // roll sobre X del robot
            DrawCube((Vector3){0, 3, 0}, 20, 6, 20, (Color){ 70, 110, 160, 255 });
            DrawCubeWires((Vector3){0, 3, 0}, 20, 6, 20, RAYWHITE);
            DrawCube((Vector3){11, 3, 0}, 2, 4, 8, ORANGE);            // frente, +X
            DrawLine3D((Vector3){0, 6.1f, 0}, (Vector3){16, 6.1f, 0}, ORANGE);
        rlPopMatrix();
        EndMode3D();

        // Texto
        int x = 10, y = 10, dy = 22;
        DrawText(TextFormat("Puerto %s  %s", puerto, serie_abierto() ? "abierto" : "sin abrir"), x, y, 20, RAYWHITE); y += dy;
        int vieja = (ahora - t_ultima) > 0.2;
        DrawText(TextFormat("Tramas %u por s   ok %u   crc malo %u   basura %u bytes",
                 tramas_s, p.ok, p.err_crc, p.basura), x, y, 20, vieja ? RED : RAYWHITE); y += dy;
        if (hay_trama) {
            const char *est = (t.flags & FLAG_CALIBRANDO) ? "CALIBRANDO"
                            : (t.flags & FLAG_CALIBRADA)  ? "CALIBRADA" : "SIN CALIBRAR";
            DrawText(TextFormat("Flags 0x%02X  %s", t.flags, est), x, y, 20,
                     (t.flags & FLAG_CALIBRADA) ? GREEN : YELLOW); y += dy;
            DrawText(TextFormat("gz %7.1f dps   yaw %7.2f grados", t.gz / 10.0f, yaw), x, y, 20, RAYWHITE); y += dy;
            DrawText(TextFormat("ax %6d mg   ay %6d mg", t.ax, t.ay), x, y, 20, RAYWHITE); y += dy;
            DrawText(TextFormat("roll %5.1f   pitch %5.1f  (estimados)", roll, pitch), x, y, 20, GRAY); y += dy;
            const uint8_t *b = t.crudo;
            DrawText(TextFormat("%02X %02X | %02X | %02X %02X | %02X %02X | %02X %02X | %02X %02X | %02X",
                     b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7], b[8], b[9], b[10], b[11]),
                     x, y, 20, SKYBLUE); y += dy;
            DrawText("cab    flg   gz      yaw     ax      ay    crc", x, y, 16, GRAY); y += dy;
        } else {
            DrawText("Esperando tramas", x, y, 20, YELLOW); y += dy;
        }
        DrawText("C calibra   ESC sale", x, GetScreenHeight() - 30, 18, GRAY);

        int gw = 500, gh = 110, gx = GetScreenWidth() - gw - 10;
        graficar(hist_gz,  gx, GetScreenHeight() - 2 * gh - 20, gw, gh, 500.0f, ORANGE, "gz, +-500 dps");
        graficar(hist_yaw, gx, GetScreenHeight() - gh - 10,     gw, gh, 180.0f, SKYBLUE, "yaw, +-180 grados");

        EndDrawing();
    }

    serie_cerrar();
    CloseWindow();
    return 0;
}
