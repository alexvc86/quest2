"""Short on-device visual smoke test. Restores the exact original preferences.

Run only while the user is not changing settings: this restarts the Quest app.
It does not change the PS5 payload, safety boundaries or game controls.
"""
import argparse
import pathlib
import subprocess
import time
import xml.etree.ElementTree as ET

parser = argparse.ArgumentParser()
parser.add_argument("--device", required=True)
parser.add_argument("--output", required=True)
args = parser.parse_args()
root = pathlib.Path(__file__).resolve().parents[1]
output = pathlib.Path(args.output).resolve()
output.mkdir(parents=True, exist_ok=True)
base = [str(root / "tools/android/platform-tools/adb.exe"), "-s", args.device]
package = "com.questdirect.app"

def adb(*command):
    return subprocess.check_output(base + list(command), timeout=20)

def launch():
    adb("shell", "am", "start", "-n", package + "/.MainActivity")

def replace_preferences(data):
    local = output / "smoke-preferences.xml"
    local.write_bytes(data)
    adb("push", str(local), "/data/local/tmp/qd-smoke-preferences.xml")
    adb("shell", "run-as", package, "cp", "/data/local/tmp/qd-smoke-preferences.xml", "shared_prefs/screen.xml")

adb("shell", "am", "force-stop", package)
original = adb("exec-out", "run-as", package, "cat", "shared_prefs/screen.xml")
(output / "preferences-before-smoke.xml").write_bytes(original)
try:
    scenarios = [
        ("cinema-dynamic-curved", {"environment": 0, "lightMode": 0, "curve": .85}, 34),
        ("space-fixed", {"environment": 1, "lightMode": 1, "hue": .72}, 8),
        ("void-flat", {"environment": 2, "curve": 0}, 8),
        ("cinema-fixed-flat", {"environment": 0, "curve": 0, "lightMode": 1, "hue": .06}, 8),
    ]
    for name, changes, duration in scenarios:
        adb("shell", "am", "force-stop", package)
        document = ET.fromstring(original)
        for key, value in changes.items():
            item = document.find(f"float[@name='{key}']")
            if item is None:
                item = ET.SubElement(document, "float", name=key)
            item.set("value", str(float(value)))
        replace_preferences(ET.tostring(document, encoding="utf-8", xml_declaration=True))
        launch()
        time.sleep(duration)
        pid = adb("shell", "pidof", package).decode().strip()
        log = adb("logcat", "-d", "--pid=" + pid, "-s", "QuestDirect:I", "QuestDirectXR:I", "AndroidRuntime:E", "VrApi:I")
        (output / (name + ".log")).write_bytes(log)
        if b"FATAL EXCEPTION" in log or b"Environment shader:" in log or b"failed:" in log:
            raise RuntimeError("Runtime error in " + name)
        if b"video fps=" not in log:
            raise RuntimeError("No live video in " + name)
        (output / (name + ".png")).write_bytes(adb("exec-out", "screencap", "-p"))
        print("Captured " + name + ", live video confirmed", flush=True)
finally:
    adb("shell", "am", "force-stop", package)
    replace_preferences(original)
    launch()
    restored = adb("exec-out", "run-as", package, "cat", "shared_prefs/screen.xml")
    if restored != original:
        raise RuntimeError("Preferences did not restore exactly; backup is in output directory")
    print("Original preferences restored; QuestDirect running", flush=True)
