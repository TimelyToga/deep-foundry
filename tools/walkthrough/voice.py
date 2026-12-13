"""Make local voice takes. Keys allow a single changed line to be recut."""
import hashlib
from pathlib import Path
import os

os.environ.setdefault("OMP_NUM_THREADS", "4")
import numpy as np
import onnxruntime as rt
import soundfile as sf
from kokoro_onnx import Kokoro

script = Path(__file__).with_name("tour.txt")
pronunciation = {
    "98,304": "ninety eight thousand, three hundred and four",
    "2,000": "two thousand", "437": "four hundred and thirty seven",
    "237": "two hundred and thirty seven", "32": "thirty two",
    "67": "sixty seven", "64": "sixty four", "40": "forty",
    "Shift F": "shift plus F", "Hold S ": "Hold ess ", "Press G": "Press gee",
    "press P.": "press pee.", "Press X": "Press ex", "Press L": "Press ell",
    "then T for": "then tee for", "with C.": "with see.", "Press B for": "Press bee for", "Press E to": "Press ee to",
    "in C.": "in see.", "Helios": "Helios", "Viridia": "Viridia",
    "Pyra": "Pie rah", "Nix": "Nicks", "Pelagos": "Pell a goss", "cryogel": "cryo gel",
}
pace = {"classic": .96, "grid": 1.04, "routes": 1.02, "second": .97,
        "home": .98, "extend": 1.04, "tech": 1.04}


def engine():
    options = rt.SessionOptions()
    options.intra_op_num_threads = 4
    options.inter_op_num_threads = 1
    model = rt.InferenceSession("kokoro-v1.0.onnx", sess_options=options,
                                providers=["CPUExecutionProvider"])
    return Kokoro.from_session(model, "voices-v1.0.bin")


def take(net, line, output, speed):
    voice = net.get_voice_style("af_heart")*.81 + net.get_voice_style("af_bella")*.19
    data, rate = net.create(line, voice=voice, speed=speed, lang="en-us", trim=True,
                            sentence_pause=.20, clause_pause=.075)
    data = data.astype(np.float64)
    first, last = np.flatnonzero(np.abs(data) > .006)[[0, -1]]
    data = data[max(0, first-1800):last+3200]
    data[:240] *= np.linspace(0, 1, 240)
    data[-240:] *= np.linspace(1, 0, 240)
    sf.write(output, data*.83/np.abs(data).max(), rate, subtype="PCM_24")


def main():
    net = None
    for raw in script.read_text().splitlines():
        if not raw or raw.startswith("#"):
            continue
        name, _, _, _, line, _ = raw.split("|")
        line = line.replace("’", "'")
        for written, spoken in pronunciation.items():
            line = line.replace(written, spoken)
        speed = pace.get(name, 1.01)
        key = hashlib.sha256((line + str(speed)).encode()).hexdigest()
        output = Path("audio") / (name + ".wav")
        stamp = output.with_suffix(".key")
        if output.is_file() and stamp.is_file() and stamp.read_text() == key:
            continue
        if net is None:
            net = engine()
        print(name, flush=True)
        take(net, line, output, speed)
        stamp.write_text(key)


if __name__ == "__main__":
    main()
