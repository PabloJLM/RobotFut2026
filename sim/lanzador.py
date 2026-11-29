"""Ventana de inicio. Se abre cuando simulador.py se llama sin argumentos.

Deja elegir el modo, el puerto y las opciones, y si hace falta arranca la PCB falsa.
Solo usa tkinter, que viene con Python en Windows.
"""
import atexit
import os
import subprocess
import sys
import time
import tkinter as tk
from tkinter import ttk, filedialog, messagebox

import yaml

AQUI = os.path.dirname(os.path.abspath(__file__))
PUERTO_FALSA = 7777


def listar_puertos():
    try:
        from serial.tools import list_ports
        return ['%s  %s' % (p.device, p.description) for p in sorted(list_ports.comports())]
    except Exception:
        return []


def arrancar_pcb_falsa(asist):
    cmd = [sys.executable, os.path.join(AQUI, 'pcb_falsa.py'), '--puerto', str(PUERTO_FALSA)]
    if not asist:
        cmd.append('--sin-asist')
    flags = subprocess.CREATE_NEW_CONSOLE if os.name == 'nt' else 0
    proc = subprocess.Popen(cmd, creationflags=flags)
    atexit.register(proc.terminate)
    time.sleep(0.5)  # tiempo para que abra el servidor
    return proc


def pedir_opciones(args):
    """Llena args con lo que elija el usuario. Devuelve False si cierra la ventana."""
    raiz = tk.Tk()
    raiz.title('Robofut 2026 simulador')
    raiz.resizable(False, False)
    marco = ttk.Frame(raiz, padding=14)
    marco.grid()

    modo = tk.StringVar(value='usb')
    puerto = tk.StringVar()
    baud = tk.StringVar()
    config = tk.StringVar(value=args.config)
    vista = tk.StringVar(value=args.vista)
    juego = tk.StringVar(value='libre' if args.libre else 'partido')
    con_ia = tk.BooleanVar(value=True)
    ver_logs = tk.BooleanVar(value=False)
    asist = tk.BooleanVar(value=True)
    ok = {'valor': False}

    def baud_de_config():
        try:
            with open(config.get(), encoding='utf-8') as f:
                baud.set(str(yaml.safe_load(f)['enlace']['baud']))
        except Exception:
            baud.set('115200')

    ttk.Label(marco, text='Modo').grid(row=0, column=0, sticky='w')
    fila_modo = ttk.Frame(marco)
    fila_modo.grid(row=0, column=1, columnspan=2, sticky='w')
    for txt, val in (('PCB por USB', 'usb'), ('PCB falsa', 'falsa'), ('Teclado', 'teclado')):
        ttk.Radiobutton(fila_modo, text=txt, variable=modo, value=val,
                        command=lambda: actualizar_estado()).pack(side='left', padx=(0, 10))

    ttk.Label(marco, text='Puerto').grid(row=1, column=0, sticky='w', pady=4)
    combo = ttk.Combobox(marco, textvariable=puerto, width=38)
    combo.grid(row=1, column=1, sticky='w')

    def refrescar():
        lista = listar_puertos()
        combo['values'] = lista
        if lista and not puerto.get():
            puerto.set(lista[0])
    boton_ref = ttk.Button(marco, text='Actualizar', command=refrescar)
    boton_ref.grid(row=1, column=2, padx=(6, 0))

    ttk.Label(marco, text='Baudios').grid(row=2, column=0, sticky='w', pady=4)
    entrada_baud = ttk.Entry(marco, textvariable=baud, width=12)
    entrada_baud.grid(row=2, column=1, sticky='w')

    ttk.Label(marco, text='Config').grid(row=3, column=0, sticky='w', pady=4)
    ttk.Entry(marco, textvariable=config, width=40).grid(row=3, column=1, sticky='w')

    def buscar():
        ruta = filedialog.askopenfilename(initialdir=AQUI, filetypes=[('YAML', '*.yaml *.yml')])
        if ruta:
            config.set(ruta)
            baud_de_config()
    ttk.Button(marco, text='Buscar', command=buscar).grid(row=3, column=2, padx=(6, 0))

    ttk.Label(marco, text='Vista').grid(row=4, column=0, sticky='w', pady=4)
    fila_vista = ttk.Frame(marco)
    fila_vista.grid(row=4, column=1, columnspan=2, sticky='w')
    for txt, val in (('3D orbital', 'orbital'), ('Planta desde arriba', 'planta')):
        ttk.Radiobutton(fila_vista, text=txt, variable=vista, value=val).pack(side='left', padx=(0, 10))

    ttk.Label(marco, text='Juego').grid(row=5, column=0, sticky='w', pady=4)
    fila_juego = ttk.Frame(marco)
    fila_juego.grid(row=5, column=1, columnspan=2, sticky='w')
    for txt, val in (('Partido', 'partido'), ('Libre, practicar tiros', 'libre')):
        ttk.Radiobutton(fila_juego, text=txt, variable=juego, value=val,
                        command=lambda: actualizar_estado()).pack(side='left', padx=(0, 10))

    chk_ia = ttk.Checkbutton(marco, text='Rival con IA', variable=con_ia)
    chk_ia.grid(row=6, column=1, sticky='w')
    chk_logs = ttk.Checkbutton(marco, text='Ver logs del robot en consola', variable=ver_logs)
    chk_logs.grid(row=7, column=1, sticky='w')
    chk_asist = ttk.Checkbutton(marco, text='Asistencia de rumbo en la PCB falsa', variable=asist)
    chk_asist.grid(row=8, column=1, sticky='w')

    def actualizar_estado():
        m = modo.get()
        usb = 'normal' if m == 'usb' else 'disabled'
        combo.configure(state=usb)
        boton_ref.configure(state=usb)
        entrada_baud.configure(state=usb)
        chk_logs.configure(state='disabled' if m == 'teclado' else 'normal')
        chk_asist.configure(state='normal' if m == 'falsa' else 'disabled')
        chk_ia.configure(state='disabled' if juego.get() == 'libre' else 'normal')

    def iniciar():
        m = modo.get()
        if m == 'usb':
            p = puerto.get().split()[0] if puerto.get().strip() else ''
            if not p:
                messagebox.showerror('Falta el puerto', 'Conecta la PCB y elige su puerto.')
                return
            try:
                args.baud = int(baud.get())
            except ValueError:
                messagebox.showerror('Baudios', 'Los baudios deben ser un número entero.')
                return
            args.puerto = p
        elif m == 'falsa':
            arrancar_pcb_falsa(asist.get())
            args.puerto = 'socket://localhost:%d' % PUERTO_FALSA
        else:
            args.teclado = True
        if not os.path.isfile(config.get()):
            messagebox.showerror('Config', 'No existe el archivo de configuración.')
            return
        args.config = config.get()
        args.vista = vista.get()
        args.libre = juego.get() == 'libre'
        args.sin_ia = not con_ia.get()
        args.ver_logs = ver_logs.get()
        ok['valor'] = True
        raiz.destroy()

    botones = ttk.Frame(marco)
    botones.grid(row=9, column=0, columnspan=3, pady=(12, 0), sticky='e')
    ttk.Button(botones, text='Salir', command=raiz.destroy).pack(side='right')
    ttk.Button(botones, text='Iniciar', command=iniciar).pack(side='right', padx=6)
    raiz.bind('<Return>', lambda e: iniciar())

    baud_de_config()
    refrescar()
    actualizar_estado()
    raiz.mainloop()
    return ok['valor']
