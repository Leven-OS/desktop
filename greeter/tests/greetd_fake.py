#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Leven OS contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Náhradní greetd pro zkoušky, neinstaluje se. Secret je „spravne“. Účet petr nemá secret, tereza ho musí změnit.
   greetd_fake.py <socket>   Na výstup píše, co přišlo, passwords ne."""
import json, os, socket, struct, sys, time

def send(c, **o):
    d = json.dumps(o).encode(); c.sendall(struct.pack("=I", len(d)) + d)

def receive(c):
    h = c.recv(4, socket.MSG_WAITALL)
    if len(h) < 4: return None
    return json.loads(c.recv(struct.unpack("=I", h)[0], socket.MSG_WAITALL))

def ask(c, text="Password: "): send(c, type="auth_message", auth_message_type="secret", auth_message=text)

def serve(c):
    who, step, opened = None, 0, False
    while (z := receive(c)) is not None:
        t = z["type"]
        if t == "create_session":
            # Real greetd rejects a second attempt while one is in progress
            if opened:
                print("FAIL two attempts at once", flush=True); send(c, type="error", error_type="error", description="session already open"); continue
            who, step, opened = z["username"], 0, True
            print("account", who, flush=True)
            if who == "petr": send(c, type="success")
            elif who == os.environ.get("PIN_USER"): step = -1; ask(c, "PIN: ")
            else: ask(c)
        elif t == "post_auth_message_response":
            step += 1; time.sleep(float(os.environ.get("DELAY", "0.8")))
            success = z.get("response") == "spravne"
            # The PIN module: an empty answer goes on to the password, "123456" is the PIN
            if step == 0:
                if z.get("response") == "": print("skipped", flush=True); ask(c)
                elif z.get("response") == "123456": print("pin", flush=True); send(c, type="success")
                else: print("is_bad_pin", flush=True); send(c, type="error", error_type="auth_error", description="AUTH_ERR")
            elif who == "tereza" and step == 1 and success: send(c, type="auth_message", auth_message_type="info", auth_message="Heslo vypršelo"); 
            elif who == "tereza" and step == 2: ask(c, "Nové heslo: ")
            elif who == "tereza" and step == 3 and z.get("response"): print("newer secret", flush=True); send(c, type="success")
            elif success: print("spravne", flush=True); send(c, type="success")
            else: print("is_bad", flush=True); send(c, type="error", error_type="auth_error", description="AUTH_ERR")
        elif t == "cancel_session": opened = False; send(c, type="success")
        elif t == "start_session": print("start", " ".join(z["cmd"]), "|", " ".join(z["env"]), flush=True); send(c, type="success")

s = socket.socket(socket.AF_UNIX); s.bind(sys.argv[1]); s.listen()
while True:
    c, _ = s.accept()
    try: serve(c)
    except (ConnectionError, BrokenPipeError): pass
