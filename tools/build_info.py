# Wird von PlatformIO vor dem Bauen ausgeführt (siehe platformio.ini).
import os

Import("env")  # noqa: F821

# Adresse der Installationsseite, aus der die WebUI Updates holt.
url = os.environ.get("UPDATE_URL", "").strip()
if url:
    env.Append(CPPDEFINES=[("UPDATE_URL", env.StringifyMacro(url.rstrip("/") + "/"))])  # noqa: F821

# Den Benutzerordner nicht in die Firmware schreiben.
home = os.path.expanduser("~")
for path in {home, home.replace("\\", "/")}:
    env.Append(CCFLAGS=["-ffile-prefix-map=%s=~" % path.replace("\\", "/")])  # noqa: F821
