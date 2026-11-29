#include <windows.h>
#include <stdio.h>
#include "serie.h"

static HANDLE h = INVALID_HANDLE_VALUE;

int serie_abrir(const char *puerto)
{
    char ruta[64];
    snprintf(ruta, sizeof ruta, "\\.\%s", puerto);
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

int serie_escribir(const uint8_t *buf, int n)
{
    DWORD m = 0;
    if (h == INVALID_HANDLE_VALUE) return -1;
    if (!WriteFile(h, buf, (DWORD)n, &m, NULL)) { serie_cerrar(); return -1; }
    return (int)m;
}
