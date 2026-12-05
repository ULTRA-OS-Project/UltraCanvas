#!/usr/bin/env python3
"""How well is a text-to-speech voice understood? Speak sentences, transcribe
the audio back with whisper.cpp, count the words that came back wrong.

A voice that sounds fine to its author can still be unintelligible: a
phonemiser that drops sounds, a wrong language model, a broken voice file.
This measures it without a listener, so an engine or voice can be compared
with another and re-measured when either is updated. The first measurement
(Moonshine 0.1.6 against Piper 1.8.0, the German Thorsten medium voice) is in
Docs/Modules/UltraAI/Adapters.md, "moonshine", Limits.

The engine is any command that reads the text on standard input and writes a
WAV file; "{out}" in it is replaced by the file's path:

  # the UltraAI Moonshine adapter (build with -DULTRAAI_ADAPTER_MOONSHINE=ON)
  python3 scripts/tts_roundtrip.py --language de \\
      --speak "build/tests/ultraai_moonshine_say --assets <voices> --language de-de --out {out}" \\
      --whisper-cli <whisper-cli> --whisper-model <ggml-small.bin>

  # Piper's own engine, for comparison (pip install piper-tts; GPL-3.0)
  python3 scripts/tts_roundtrip.py --language de \\
      --speak "python3 -m piper -m de_DE-thorsten-medium.onnx -f {out}" \\
      --whisper-cli <whisper-cli> --whisper-model <ggml-small.bin>

whisper-cli is in whisper.cpp's release archives; ggml-small.bin is the model
UltraAI's catalogue calls "Whisper Small". The result depends on the Whisper
model: compare runs made with the same one. Whisper makes mistakes of its
own (it writes "kaputt gegangen" for "kaputtgegangen"), so a few per cent is
the floor, not zero; a good voice is below ten.

Exit status: 0, or 1 when the word error rate is above --max-wer, or 2 when
the engine or whisper-cli could not be run.
"""

import argparse
import json
import os
import re
import shlex
import subprocess
import sys
import tempfile
import time
import unicodedata
import wave

SENTENCES = {
    "de": [
        "Entschuldigung, wo ist der nächste Bahnhof?",
        "Ich muss den Zug um halb neun erreichen.",
        "Die Besprechung wurde verschoben, weil die Hälfte des Teams am Flughafen feststeckt.",
        "Könnten Sie mir bitte sagen, ob dieses Gericht Nüsse enthält? Ich bin allergisch.",
        "Ich möchte diese Jacke zurückgeben; der Reißverschluss ist nach zwei Tagen kaputtgegangen.",
        "Wie viel kostet eine Fahrkarte nach München und zurück?",
        "Bitte rufen Sie einen Arzt, meiner Frau geht es nicht gut.",
        "Das Hotelzimmer ist für drei Nächte auf den Namen Schneider reserviert.",
        "Wir treffen uns morgen um Viertel nach zehn vor dem Rathaus.",
        "Können Sie das bitte etwas langsamer wiederholen? Ich habe es nicht verstanden.",
    ],
    "en": [
        "Excuse me, where is the nearest train station?",
        "I have to catch the train at half past eight.",
        "The meeting was postponed because half of the team is stuck at the airport.",
        "Could you tell me whether this dish contains nuts? I am allergic.",
        "I would like to return this jacket; the zip broke after two days.",
        "How much is a return ticket to Manchester?",
        "Please call a doctor, my wife is not feeling well.",
        "The hotel room is booked for three nights under the name Taylor.",
        "We are meeting tomorrow at a quarter past ten in front of the town hall.",
        "Could you repeat that a little more slowly, please? I did not understand it.",
    ],
}


def words(text):
    """The words of a sentence, as compared: lower case, no punctuation."""
    text = unicodedata.normalize("NFC", text).lower().replace("-", " ")
    return "".join(c if c.isalnum() or c.isspace() else " " for c in text).split()


def word_errors(reference, heard):
    """(errors, reference words): the edit distance between the two word lists."""
    ref, hyp = words(reference), words(heard)
    row = list(range(len(hyp) + 1))
    for i in range(1, len(ref) + 1):
        diagonal, row[0] = row[0], i
        for j in range(1, len(hyp) + 1):
            diagonal, row[j] = row[j], min(row[j] + 1, row[j - 1] + 1, diagonal + (ref[i - 1] != hyp[j - 1]))
    return row[-1], len(ref)


def wav_seconds(path):
    with wave.open(path, "rb") as w:
        return w.getnframes() / float(w.getframerate())


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--speak", required=True, help='the engine: reads text on standard input, writes the WAV "{out}"')
    parser.add_argument("--whisper-cli", required=True, help="whisper.cpp's whisper-cli")
    parser.add_argument("--whisper-model", required=True, help="a whisper.cpp ggml model, e.g. ggml-small.bin")
    parser.add_argument("--language", default="de", help="Whisper's language code; picks the built-in sentences (de, en)")
    parser.add_argument("--sentences", help="a UTF-8 file, one sentence a line, instead of the built-in ones")
    parser.add_argument("--max-wer", type=float, help="fail (exit 1) when the word error rate in per cent is above this")
    parser.add_argument("--json", action="store_true", help="print the result as JSON")
    parser.add_argument("--keep", help="keep the WAV files in this folder")
    args = parser.parse_args()

    if "{out}" not in args.speak:
        parser.error('--speak must name the output file as "{out}"')
    if args.sentences:
        with open(args.sentences, encoding="utf-8") as f:
            sentences = [line.strip() for line in f if line.strip()]
    elif args.language in SENTENCES:
        sentences = SENTENCES[args.language]
    else:
        parser.error("no built-in sentences for --language %s; give --sentences" % args.language)

    folder = args.keep or tempfile.mkdtemp(prefix="tts-roundtrip-")
    os.makedirs(folder, exist_ok=True)
    whisper_env = dict(os.environ)
    whisper_dir = os.path.dirname(os.path.abspath(args.whisper_cli))
    whisper_env["LD_LIBRARY_PATH"] = whisper_dir + os.pathsep + whisper_env.get("LD_LIBRARY_PATH", "")

    rows, errors, total, speak_seconds, audio_seconds = [], 0, 0, 0.0, 0.0
    for index, sentence in enumerate(sentences):
        out = os.path.join(folder, "sentence-%02d.wav" % index)
        if os.path.exists(out):
            os.remove(out)
        command = [part.replace("{out}", out) for part in shlex.split(args.speak)]
        started = time.time()
        try:
            spoken = subprocess.run(command, input=sentence.encode("utf-8"), capture_output=True)
        except OSError as e:
            print("tts_roundtrip: could not run the engine: %s" % e, file=sys.stderr)
            return 2
        speak_seconds += time.time() - started
        if spoken.returncode != 0 or not os.path.exists(out):
            print("tts_roundtrip: the engine failed on sentence %d: %s" % (index + 1, spoken.stderr.decode("utf-8", "replace").strip()[-400:]), file=sys.stderr)
            return 2
        audio_seconds += wav_seconds(out)
        try:
            heard = subprocess.run([args.whisper_cli, "-m", args.whisper_model, "-l", args.language, "-f", out, "-nt", "-np"],
                                   capture_output=True, env=whisper_env)
        except OSError as e:
            print("tts_roundtrip: could not run whisper-cli: %s" % e, file=sys.stderr)
            return 2
        if heard.returncode != 0:
            print("tts_roundtrip: whisper-cli failed: %s" % heard.stderr.decode("utf-8", "replace").strip()[-400:], file=sys.stderr)
            return 2
        text = " ".join(heard.stdout.decode("utf-8", "replace").split())
        wrong, count = word_errors(sentence, text)
        errors += wrong
        total += count
        rows.append({"sentence": sentence, "heard": text, "errors": wrong, "words": count})

    wer = 100.0 * errors / total if total else 0.0
    # The engine's time includes starting it and loading the voice, once a sentence.
    result = {"language": args.language, "sentences": len(sentences), "words": total, "errors": errors,
              "wer_percent": round(wer, 1), "audio_seconds": round(audio_seconds, 1),
              "engine_seconds": round(speak_seconds, 1), "rows": rows}
    if args.json:
        print(json.dumps(result, ensure_ascii=False, indent=2))
    else:
        for row in rows:
            if row["errors"]:
                print("  [%d of %d] %s" % (row["errors"], row["words"], row["heard"]))
        print("word errors: %d of %d = %.1f %%   (%d sentences, %.1f s of audio, engine %.1f s)"
              % (errors, total, wer, len(sentences), audio_seconds, speak_seconds))
    if args.max_wer is not None and wer > args.max_wer:
        print("tts_roundtrip: %.1f %% is above --max-wer %.1f" % (wer, args.max_wer), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
