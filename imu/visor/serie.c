#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "serie.h"

static HANDLE h = INVALID_HANDLE_VALUE;

int serie_abrir(const char *puerto)
{
    char ruta[64];
    snprintf(ruta, sizeof ruta, "\\\\.\\%s", puerto);
    h = CreateFileA(ruta, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return -1;

    DCB dcb = {0};
    dcb.DCBlength = sizeof dcb;
    GetCommState(h, &dcb);
    dcb.BaudRate = 115200;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary = TRUE;
    dcb.fParity = FALSE;
    dcb.fOutxCtsFlow = FALSE;
    dcb.fOutxDsrFlow = FALSE;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;
    dcb.fNull = FALSE;
    dcb.fAbortOnError = FALSE;
    if (!SetCommState(h, &dcb)) { serie_cerrar(); return -1; }

    // Lectura que regresa de inmediato con lo que haya
    COMMTIMEOUTS t = {0};
    t.ReadIntervalTimeout = MAXDWORD;
    t.WriteTotalTimeoutConstant = 50;
    SetCommTimeouts(h, &t);
    PurgeComm(h, PURGE_RXCLEAR | PURGE_TXCLEAR);
    return 0;
}

void serie_cerrar(void)
{
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    h = INVALID_HANDLE_VALUE;
}

int serie_abierto(void) { return h != INVALID_HANDLE_VALUE; }

int serie_leer(uint8_t *buf, int max)
{
    DWORD n = 0;
    if (h == INVALID_HANDLE_VALUE) return -1;
    if (!ReadFile(h, buf, (DWORD)max, &n, NULL)) { serie_cerrar(); return -1; }
    return (int)n;
}

// Lee los COM presentes del registro, ordenados por numero
int serie_listar(char nombres[][16], int max)
{
    HKEY k;
    int n = 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KEY_READ, &k) != ERROR_SUCCESS)
        return 0;
    for (DWORD i = 0; n < max; i++) {
        char valor[256], dato[16];
        DWORD lv = sizeof valor, ld = sizeof dato, tipo;
        LONG r = RegEnumValueA(k, i, valor, &lv, NULL, &tipo, (BYTE *)dato, &ld);
        if (r == ERROR_NO_MORE_ITEMS) break;
        if (r != ERROR_SUCCESS || tipo != REG_SZ) continue;
        dato[sizeof dato - 1] = 0;
        snprintf(nombres[n++], 16, "%s", dato);
    }
    RegCloseKey(k);

    for (int a = 1; a < n; a++) {
        for (int b = a; b > 0 && atoi(nombres[b] + 3) < atoi(nombres[b - 1] + 3); b--) {
            char tmp[16];
            memcpy(tmp, nombres[b], 16);
            memcpy(nombres[b], nombres[b - 1], 16);
            memcpy(nombres[b - 1], tmp, 16);
        }
    }
    return n;
}

int serie_escribir(const uint8_t *buf, int n)
{
    DWORD m = 0;
    if (h == INVALID_HANDLE_VALUE) return -1;
    if (!WriteFile(h, buf, (DWORD)n, &m, NULL)) { serie_cerrar(); return -1; }
    return (int)m;
}
