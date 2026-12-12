#!/usr/bin/env python3
"""
ESP32 ST7789V Live Lyrics Bridge (Windows -> USB Serial -> ESP32)

Lee en tiempo real lo que suena en Windows (Spotify, YouTube, YouTube Music,
Brave, Chrome, Edge, Apple Music, VLC, etc.) usando Windows SMTC, descarga
las letras sincronizadas gratis desde LRCLIB (con cache local) y las envia
al ESP32 por USB Serial para mostrarlas estilo Instagram Stories.

Uso:
  python lyrics_bridge.py                 # Detecta puerto COM automaticamente
  python lyrics_bridge.py --port COM4     # Puerto COM manual
  python lyrics_bridge.py --offset -500   # Adelantar/atrasar letra en ms
  python lyrics_bridge.py --test          # Solo probar deteccion sin ESP32
"""

from __future__ import annotations

import argparse
import asyncio
import json
import re
import sys
import time
from dataclasses import dataclass, field
from datetime import datetime, timezone
from pathlib import Path
from typing import List, Optional, Tuple

import requests
import serial
import serial.tools.list_ports

try:
    from winrt.windows.media.control import (
        GlobalSystemMediaTransportControlsSessionManager as MediaManager,
        GlobalSystemMediaTransportControlsSessionPlaybackStatus as PlaybackStatus,
    )
except ImportError:
    print(
        "[ERROR] Falta instalar las dependencias de Windows Media Controls.\n"
        "Ejecuta en PowerShell:\n"
        "  pip install -r pc_companion/requirements.txt"
    )
    sys.exit(1)

CACHE_FILE = Path(__file__).parent / ".lyrics_cache.json"
LRCLIB_BASE = "https://lrclib.net/api"
USER_AGENT = "ESP32-ST7789V-LyricsBridge/1.0 (https://github.com/EduardoCo544/esp32-st7789v-114)"

LRC_LINE_RE = re.compile(r"\[(\d{1,3}):(\d{2})(?:\.(\d{1,3}))?\]")
ENHANCED_WORD_RE = re.compile(r"<(\d{1,3}):(\d{2})(?:\.(\d{1,3}))?>\s*([^<]+)")

NOISE_PATTERNS = [
    r"\(\s*(?:official\s+)?(?:music\s+)?video(?:\s+oficial)?\s*\)",
    r"\[\s*(?:official\s+)?(?:music\s+)?video(?:\s+oficial)?\s*\]",
    r"\(\s*(?:video\s+oficial|video\s+clip|con\s+letra|letra|lyrics?|audio(?:\s+oficial)?|official\s+audio)\s*\)",
    r"\[\s*(?:video\s+oficial|video\s+clip|con\s+letra|letra|lyrics?|audio(?:\s+oficial)?|official\s+audio)\s*\]",
    r"\(\s*(?:hd|4k|hq|visualizer|live|en\s+vivo|remaster(?:ed)?(?:\s+\d{4})?|version\s+[^)]*)\s*\)",
    r"\[\s*(?:hd|4k|hq|visualizer|live|en\s+vivo|remaster(?:ed)?(?:\s+\d{4})?|version\s+[^\]]*)\s*\]",
    r"\(\s*(?:19|20)\d{2}\s*\)",
    r"\[\s*(?:19|20)\d{2}\s*\]",
    r"\s*\|\s*.*$",
]


@dataclass
class LyricLine:
    time_ms: int
    text: str
    words: List[str] = field(default_factory=list)
    word_times_ms: List[int] = field(default_factory=list)
    end_ms: int = 0


def sanitize_field(text: str, max_len: int = 110) -> str:
    """Limpia caracteres incompatibles con el protocolo serial '|' y saltos de linea."""
    if not text:
        return ""
    cleaned = text.replace("|", " ").replace("\r", " ").replace("\n", " ")
    cleaned = re.sub(r"\s+", " ", cleaned).strip()
    if len(cleaned) > max_len:
        cleaned = cleaned[: max_len - 3].rstrip() + "..."
    return cleaned


def clean_track_metadata(raw_title: str, raw_artist: str) -> Tuple[str, str]:
    """Limpia titulos de YouTube/Spotify para mejorar coincidencias en LRCLIB."""
    title = (raw_title or "").strip()
    artist = (raw_artist or "").strip()

    # Limpiar sufijos tipicos de canales de YouTube ("Artista - Topic", "VEVO")
    artist = re.sub(r"\s*-\s*Topic$", "", artist, flags=re.IGNORECASE).strip()
    artist = re.sub(r"VEVO$", "", artist, flags=re.IGNORECASE).strip()

    # Quitar etiquetas tipo "(Video Oficial)", "[Lyrics]", etc.
    for pat in NOISE_PATTERNS:
        title = re.sub(pat, "", title, flags=re.IGNORECASE).strip()

    # En YouTube muchas veces el titulo viene como "Artista - Cancion"
    if " - " in title:
        left, right = title.split(" - ", 1)
        if not artist or artist.lower() in left.lower() or "youtube" in artist.lower() or len(left) <= 32:
            if not artist or left.lower() not in right.lower():
                artist = left.strip()
                title = right.strip()

    # Quitar "feat. ..." del titulo para mejorar busqueda exacta
    title = re.sub(r"\s*[\(\[]?\s*(?:ft\.?|feat\.?)\s+[^\)\]]+[\)\]]?", "", title, flags=re.IGNORECASE).strip()
    title = re.sub(r"\s+", " ", title).strip(" -")
    artist = re.sub(r"\s+", " ", artist).strip(" -")
    return title, artist


def ts_to_ms(minutes: str, seconds: str, frac: Optional[str]) -> int:
    m = int(minutes)
    s = int(seconds)
    ms = 0
    if frac:
        if len(frac) == 1:
            ms = int(frac) * 100
        elif len(frac) == 2:
            ms = int(frac) * 10
        else:
            ms = int(frac[:3])
    return (m * 60 + s) * 1000 + ms


def parse_lrc(lrc_text: str, total_duration_ms: int) -> List[LyricLine]:
    """Parsea LRC estandar y LRC extendido (<mm:ss.xx>) y calcula tiempos por palabra."""
    lines: List[LyricLine] = []

    for raw in lrc_text.splitlines():
        matches = list(LRC_LINE_RE.finditer(raw))
        if not matches:
            continue
        content = raw[matches[-1].end():].strip()
        if not content:
            # Linea vacia en LRC suele marcar una pausa instrumental
            for m in matches:
                t = ts_to_ms(m.group(1), m.group(2), m.group(3))
                lines.append(LyricLine(time_ms=t, text=""))
            continue

        # Detectar si trae timestamps por palabra (<mm:ss.xx>)
        ew_matches = list(ENHANCED_WORD_RE.finditer(content))
        if ew_matches:
            words = []
            wtimes = []
            for wm in ew_matches:
                wt = ts_to_ms(wm.group(1), wm.group(2), wm.group(3))
                for piece in wm.group(4).strip().split():
                    words.append(piece)
                    wtimes.append(wt)
            plain = " ".join(words)
            for m in matches:
                t = ts_to_ms(m.group(1), m.group(2), m.group(3))
                lines.append(LyricLine(time_ms=t, text=plain, words=words, word_times_ms=wtimes))
        else:
            clean_text = re.sub(r"<[^>]+>", "", content).strip()
            words = clean_text.split()
            for m in matches:
                t = ts_to_ms(m.group(1), m.group(2), m.group(3))
                lines.append(LyricLine(time_ms=t, text=clean_text, words=list(words)))

    lines.sort(key=lambda x: x.time_ms)

    # Calcular duracion y distribuir tiempos palabra por palabra proporcionalmente
    for i, ln in enumerate(lines):
        next_t = lines[i + 1].time_ms if i + 1 < len(lines) else max(total_duration_ms, ln.time_ms + 4000)
        gap_ms = max(400, next_t - ln.time_ms)

        if not ln.words:
            ln.end_ms = next_t
            continue

        if ln.word_times_ms and len(ln.word_times_ms) == len(ln.words):
            ln.end_ms = min(next_t, ln.word_times_ms[-1] + 2500)
            continue

        # Estimar ventana vocal activa (evita estirar palabras sobre un interludio de 15s)
        total_chars = sum(len(w) for w in ln.words)
        est_vocal_ms = max(1400, min(gap_ms - 150, int(total_chars * 95 + len(ln.words) * 140)))
        active_span = min(int(gap_ms * 0.88), est_vocal_ms)
        if active_span < 350:
            active_span = max(250, gap_ms - 50)

        weights = [len(w) + 2 for w in ln.words]
        w_sum = sum(weights)
        acc = 0
        wtimes = []
        for w_weight in weights:
            wtimes.append(ln.time_ms + int(active_span * acc / w_sum))
            acc += w_weight

        ln.word_times_ms = wtimes
        ln.end_ms = min(next_t, ln.time_ms + active_span + 1800)

    return lines


class LyricsCache:
    def __init__(self, path: Path):
        self.path = path
        self.data = {}
        if path.exists():
            try:
                self.data = json.loads(path.read_text(encoding="utf-8"))
            except Exception:
                self.data = {}

    def get(self, key: str) -> Optional[dict]:
        return self.data.get(key)

    def set(self, key: str, value: dict) -> None:
        self.data[key] = value
        try:
            self.path.write_text(json.dumps(self.data, ensure_ascii=False, indent=2), encoding="utf-8")
        except Exception:
            pass


def _strip_all_brackets(text: str) -> str:
    s = re.sub(r"\([^)]*\)", "", text)
    s = re.sub(r"\[[^\]]*\]", "", s)
    return re.sub(r"\s+", " ", s).strip(" -")


def _split_artists(artist: str) -> List[str]:
    if not artist:
        return []
    parts = re.split(r"\s*(?:,|&|/|\by\b|\bx\b|\bfeat\.?\b|\bft\.?\b)\s*", artist, flags=re.IGNORECASE)
    return [p.strip() for p in parts if len(p.strip()) >= 2]


def _pick_best_candidate(candidates: List[dict], title: str, artist_tokens: List[str], duration_ms: int) -> Optional[dict]:
    synced_list = [c for c in candidates if c.get("syncedLyrics")]
    if not synced_list:
        return None

    title_l = title.lower()
    target_s = (duration_ms / 1000.0) if duration_ms > 5000 else None

    def score(c: dict) -> float:
        s = 0.0
        c_title = (c.get("trackName") or "").lower()
        c_artist = (c.get("artistName") or "").lower()
        if c_title == title_l:
            s += 40.0
        elif title_l in c_title or c_title in title_l:
            s += 22.0
        for tok in artist_tokens:
            if tok.lower() in c_artist:
                s += 20.0
        if target_s is not None and c.get("duration"):
            diff = abs(float(c["duration"]) - target_s)
            s -= min(diff, 60.0) * 0.6
        return s

    synced_list.sort(key=score, reverse=True)
    return synced_list[0]


def fetch_synced_lyrics(title: str, artist: str, duration_ms: int, cache: LyricsCache) -> Optional[str]:
    """Busca letra sincronizada en LRCLIB con cascada inteligente (duetos, YouTube, etc.)."""
    base_title = _strip_all_brackets(title) or title
    cache_key = f"{artist.lower()}::{base_title.lower()}"
    cached = cache.get(cache_key)
    if cached and cached.get("syncedLyrics"):
        return cached.get("syncedLyrics")

    headers = {"User-Agent": USER_AGENT}
    artist_parts = _split_artists(artist)
    matched: Optional[dict] = None

    # 1. Busqueda exacta (/api/get)
    if base_title and artist:
        try:
            params = {"track_name": base_title, "artist_name": artist}
            if duration_ms > 5000:
                params["duration"] = int(round(duration_ms / 1000))
            r = requests.get(f"{LRCLIB_BASE}/get", params=params, headers=headers, timeout=6)
            if r.status_code == 200 and r.json().get("syncedLyrics"):
                matched = r.json()
        except Exception as exc:
            print(f"[LRCLIB] Aviso en /get: {exc}")

    # 2. Busqueda en cascada (/api/search): completo -> cada artista del dueto -> solo titulo
    if not matched and base_title:
        queries: List[str] = []
        if artist:
            queries.append(f"{artist} {base_title}")
        for ap in artist_parts:
            q = f"{ap} {base_title}"
            if q not in queries:
                queries.append(q)
        if base_title not in queries:
            queries.append(base_title)

        for q in queries:
            try:
                r = requests.get(f"{LRCLIB_BASE}/search", params={"q": q}, headers=headers, timeout=6)
                if r.status_code == 200:
                    best = _pick_best_candidate(r.json(), base_title, artist_parts, duration_ms)
                    if best:
                        matched = best
                        break
            except Exception as exc:
                print(f"[LRCLIB] Aviso en /search ('{q}'): {exc}")

    if matched and matched.get("syncedLyrics"):
        m_title = matched.get("trackName", base_title)
        m_artist = matched.get("artistName", artist)
        print(f"    [LRCLIB] Match: \"{m_title}\" — {m_artist}")
        cache.set(cache_key, {"title": m_title, "artist": m_artist, "syncedLyrics": matched["syncedLyrics"]})
        return matched["syncedLyrics"]

    return None


def auto_detect_esp32_port() -> Optional[str]:
    ports = list(serial.tools.list_ports.comports())
    keywords = ("cp210", "ch340", "ch910", "silicon labs", "usb-serial", "usb serial", "espressif", "uart")
    for p in ports:
        desc = f"{p.description} {p.manufacturer or ''}".lower()
        if any(k in desc for k in keywords):
            return p.device
    if len(ports) == 1:
        return ports[0].device
    return None


async def read_windows_media() -> Optional[dict]:
    """Obtiene la sesion activa de Windows SMTC (prefiriendo la que este en PLAYING)."""
    manager = await MediaManager.request_async()
    sessions = list(manager.get_sessions())
    chosen = None

    for sess in sessions:
        info = sess.get_playback_info()
        if info and info.playback_status == PlaybackStatus.PLAYING:
            chosen = sess
            break

    if chosen is None:
        chosen = manager.get_current_session()
    if chosen is None:
        return None

    try:
        props = await chosen.try_get_media_properties_async()
    except Exception:
        return None

    if not props or not props.title:
        return None

    pb = chosen.get_playback_info()
    playing = bool(pb and pb.playback_status == PlaybackStatus.PLAYING)

    tl = chosen.get_timeline_properties()
    pos_ms = 0
    dur_ms = 0
    last_upd_ts = None

    if tl:
        pos_ms = int(tl.position.total_seconds() * 1000)
        dur_ms = int(tl.end_time.total_seconds() * 1000)
        try:
            lu = tl.last_updated_time
            if lu and lu.year >= 2020:
                last_upd_ts = lu.timestamp()
        except Exception:
            last_upd_ts = None

    if playing and last_upd_ts is not None:
        delta_ms = int((datetime.now(timezone.utc).timestamp() - last_upd_ts) * 1000)
        if 0 <= delta_ms < 3600_000:
            pos_ms += delta_ms

    if dur_ms > 0 and pos_ms > dur_ms:
        pos_ms = dur_ms

    return {
        "app": chosen.source_app_user_model_id or "Windows Media",
        "raw_title": props.title or "",
        "raw_artist": props.artist or "",
        "playing": playing,
        "pos_ms": max(0, pos_ms),
        "dur_ms": max(0, dur_ms),
        "has_timeline": (dur_ms > 0 and last_upd_ts is not None),
    }


def evaluate_lyrics_state(lines: List[LyricLine], pos_ms: int) -> Tuple[str, str, str, int]:
    """Devuelve (prev_line, curr_line, next_line, active_word_idx) para pos_ms."""
    if not lines:
        return "", "", "", -2

    # Antes de la primera linea (Intro)
    if pos_ms < lines[0].time_ms:
        return "", "", lines[0].text, -2

    idx = 0
    for i, ln in enumerate(lines):
        if ln.time_ms <= pos_ms:
            idx = i
        else:
            break

    cur = lines[idx]

    # Linea vacia o pausa instrumental larga (> 5 s despues de terminar la linea)
    if not cur.text or (pos_ms > cur.end_ms + 3000):
        next_txt = ""
        for j in range(idx + 1, len(lines)):
            if lines[j].text:
                next_txt = lines[j].text
                break
        return "", "", next_txt, -2

    # Buscar frase anterior no vacia
    prev_txt = ""
    for j in range(idx - 1, -1, -1):
        if lines[j].text:
            prev_txt = lines[j].text
            break

    # Buscar frase siguiente no vacia
    next_txt = ""
    for j in range(idx + 1, len(lines)):
        if lines[j].text:
            next_txt = lines[j].text
            break

    # Palabra activa dentro de la linea
    active_word = 0
    if cur.word_times_ms:
        for wi, wt in enumerate(cur.word_times_ms):
            if wt <= pos_ms:
                active_word = wi
            else:
                break
    else:
        active_word = -1

    return prev_txt, cur.text, next_txt, active_word


async def main_loop(port: Optional[str], baud: int, offset_ms: int, test_mode: bool) -> None:
    ser: Optional[serial.Serial] = None
    if not test_mode:
        if not port:
            port = auto_detect_esp32_port()
        if not port:
            print("[ERROR] No encontre el ESP32 en ningun puerto COM.")
            print("  1. Verifica que este conectado por USB.")
            print("  2. Si estaba adjunto a WSL, ejecuta en PowerShell: usbipd detach --busid 1-3")
            print("  3. O especifica el puerto manual: python lyrics_bridge.py --port COM3")
            sys.exit(1)

        print(f"[SERIAL] Conectando a {port} ({baud} bps)...")
        # dtr=False / rts=False evita reiniciar el ESP32 innecesariamente en muchas placas
        ser = serial.Serial()
        ser.port = port
        ser.baudrate = baud
        ser.timeout = 0.1
        ser.dtr = False
        ser.rts = False
        ser.open()
        time.sleep(0.4)
        print(f"[SERIAL] Listo en {port}. Pon Play en Spotify o YouTube!\n")
    else:
        print("[TEST] Modo prueba sin ESP32. Pon Play en Spotify o YouTube!\n")

    def send_cmd(cmd: str) -> None:
        if ser is not None:
            ser.write((cmd + "\n").encode("utf-8"))

    cache = LyricsCache(CACHE_FILE)
    current_track_key = ""
    current_lines: List[LyricLine] = []
    last_lyric_packet = ""
    last_time_sent = 0.0
    last_playing = None

    # Reloj de respaldo para reproductores que no reportan timeline preciso
    fallback_pos_ms = 0
    fallback_last_t = time.monotonic()

    try:
        while True:
            media = await read_windows_media()
            now_mono = time.monotonic()

            if not media:
                await asyncio.sleep(0.4)
                continue

            title, artist = clean_track_metadata(media["raw_title"], media["raw_artist"])
            track_key = f"{artist}||{title}"

            # Cambio de cancion
            if track_key != current_track_key:
                current_track_key = track_key
                fallback_pos_ms = media["pos_ms"]
                fallback_last_t = now_mono
                last_lyric_packet = ""

                dur_ms = media["dur_ms"] if media["dur_ms"] > 1000 else 210_000
                print(f"\n=== Nueva cancion [{media['app']}] ===")
                print(f"    {title} — {artist or '(sin artista)'}")

                send_cmd(
                    f"@M|{sanitize_field(title, 58)}|{sanitize_field(artist, 58)}|"
                    f"{dur_ms}|{1 if media['playing'] else 0}"
                )
                send_cmd("@L||Buscando letra...||-2")

                lrc_raw = await asyncio.to_thread(fetch_synced_lyrics, title, artist, dur_ms, cache)
                if lrc_raw:
                    current_lines = parse_lrc(lrc_raw, dur_ms)
                    print(f"    [OK] Letra sincronizada cargada ({len(current_lines)} lineas)")
                else:
                    current_lines = []
                    print("    [--] Sin letra sincronizada en LRCLIB (modo ecualizador)")
                    send_cmd("@L||Sin letra sincronizada||-2")

            # Calcular posicion actual (con respaldo si el reproductor no da timeline)
            if media["has_timeline"]:
                pos_ms = media["pos_ms"]
            else:
                if media["playing"]:
                    fallback_pos_ms += int((now_mono - fallback_last_t) * 1000)
                fallback_last_t = now_mono
                pos_ms = fallback_pos_ms

            adj_pos_ms = max(0, pos_ms + offset_ms)

            # Enviar sincronizacion de barra de progreso cada 300 ms o al pausar/reanudar
            if (now_mono - last_time_sent >= 0.30) or (media["playing"] != last_playing):
                last_time_sent = now_mono
                last_playing = media["playing"]
                send_cmd(f"@T|{adj_pos_ms}|{1 if media['playing'] else 0}")

            # Evaluar linea y palabra activa
            if current_lines:
                prev_l, curr_l, next_l, widx = evaluate_lyrics_state(current_lines, adj_pos_ms)
                packet = (
                    f"@L|{sanitize_field(prev_l)}|{sanitize_field(curr_l)}|"
                    f"{sanitize_field(next_l)}|{widx}"
                )
                if packet != last_lyric_packet:
                    last_lyric_packet = packet
                    send_cmd(packet)
                    if curr_l:
                        words = curr_l.split()
                        w_mark = words[widx] if 0 <= widx < len(words) else curr_l
                        secs = adj_pos_ms // 1000
                        print(f"  [{secs // 60:02d}:{secs % 60:02d}] {curr_l}   <-- [{w_mark}]")

            await asyncio.sleep(0.08)

    except KeyboardInterrupt:
        print("\nDetenido por el usuario. Devolviendo el ESP32 a modo demo...")
        send_cmd("@DEMO")
    finally:
        if ser is not None and ser.is_open:
            ser.close()


def parse_args() -> argparse.Namespace:
    ap = argparse.ArgumentParser(description="Puente Windows (Spotify/YouTube) -> LRCLIB -> ESP32 ST7789V")
    ap.add_argument("--port", "-p", default=None, help="Puerto COM del ESP32 (ej. COM3). Auto-detecta si se omite.")
    ap.add_argument("--baud", "-b", type=int, default=115200, help="Baudrate serial (default: 115200)")
    ap.add_argument("--offset", "-o", type=int, default=0, help="Ajuste de sincronizacion en ms (ej. -500 o +400)")
    ap.add_argument("--test", action="store_true", help="Ejecutar sin abrir puerto COM (solo consola)")
    return ap.parse_args()


if __name__ == "__main__":
    args = parse_args()
    asyncio.run(main_loop(args.port, args.baud, args.offset, args.test))
