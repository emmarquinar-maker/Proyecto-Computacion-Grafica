"""Órdenes de voz locales para PoolUNT. Ejecutar desde la raíz del proyecto."""
import argparse
import json
import re
import shutil
import subprocess
import threading
import time
import unicodedata
from pathlib import Path

CONTROL = Path(".voz")
COMMAND = CONTROL / "orden.txt"
REPLY = CONTROL / "respuesta.txt"
VOICE = "es"
audio_lock = threading.Lock()


def classify(text):
    text = "".join(c for c in unicodedata.normalize("NFD", text.lower())
                   if not unicodedata.combining(c))
    words = re.findall(r"[a-z0-9]+", text)
    aliases = {"enzo": "Enzo", "renzo": "Renzo", "fabrizio": "Fabrizio",
               "fabricio": "Fabrizio", "akemi": "Akemi", "gustavo": "Gustavo", "frank": "Frank"}
    people = {aliases[word] for word in words if word in aliases}
    if len(people) != 1:
        return None
    person = people.pop()
    if set(words) & {"detente", "para", "alto", "detener"}:
        return person + " DETENER"
    if not set(words) & {"ve", "anda", "dirigete", "camina", "vaya"}:
        return None
    phrase = " ".join(words)
    destinations = {
        "A1": r"\ba\s*(?:1|uno)\b", "A2": r"\ba\s*(?:2|dos)\b",
        "A3": r"\ba\s*(?:3|tres)\b", "B2": r"\bb(?:e)?\s*(?:2|dos)\b",
        "VEREDA": r"\bvereda\b", "PARQUE": r"\bparque\b",
    }
    matches = [code for code, pattern in destinations.items() if re.search(pattern, phrase)]
    return person + " " + matches[0] if len(matches) == 1 else None

def send(command):
    if COMMAND.exists():
        print("Hay una orden pendiente. Comprueba que PoolUNT esté abierto.")
        return
    temporary = COMMAND.with_suffix(".tmp")
    temporary.write_text(command + "\n", encoding="utf-8")
    temporary.replace(COMMAND)


def responses(stop):
    while not stop.wait(.08):
        try:
            with audio_lock:
                REPLY.rename(REPLY.with_suffix(".leyendo"))
                pending = REPLY.with_suffix(".leyendo")
                message = pending.read_text(encoding="utf-8").strip()
                pending.unlink()
                print("\nPoolUNT:", message, flush=True)
                if shutil.which("espeak-ng"):
                    subprocess.run(["espeak-ng", "-v", VOICE, message], check=False)
        except FileNotFoundError:
            continue


def listen(model):
    import sounddevice as sd
    from vosk import KaldiRecognizer
    rate = int(sd.query_devices(kind="input")["default_samplerate"])
    recognizer = KaldiRecognizer(model, rate)
    fragments = []
    with audio_lock, sd.RawInputStream(samplerate=rate, channels=1, dtype="int16") as stream:
        print("Habla ahora. Tienes cuatro segundos.", flush=True)
        remaining = rate * 4
        while remaining:
            size = min(4000, remaining)
            data, overflow = stream.read(size)
            if overflow:
                print("Aviso: se perdieron algunas muestras del micrófono.")
            if recognizer.AcceptWaveform(bytes(data)):
                fragments.append(json.loads(recognizer.Result()).get("text", ""))
            remaining -= size
        fragments.append(json.loads(recognizer.FinalResult()).get("text", ""))
    return " ".join(fragments).strip()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--texto", action="store_true", help="Probar sin micrófono")
    parser.add_argument("--modelo", default="vosk-model-small-es-0.42")
    args = parser.parse_args()
    model = None
    if not args.texto:
        from vosk import Model
        model = Model(args.modelo)
    CONTROL.mkdir(exist_ok=True)
    stop = threading.Event()
    reader = threading.Thread(target=responses, args=(stop,), daemon=True)
    reader.start()
    print("Ejemplos: Akemi, ve al parque / Frank, detente")
    try:
        while True:
            text = input("Escribe la orden: " if args.texto else "Enter para hablar: ")
            if not args.texto:
                text = listen(model)
                print("Entendí:", text or "(silencio)")
            command = classify(text)
            if command:
                send(command)
            else:
                print("Indica un avatar y un destino válido, o pide que se detenga.")
    except (EOFError, KeyboardInterrupt):
        pass
    finally:
        stop.set()


if __name__ == "__main__":
    main()
