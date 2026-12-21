#!/usr/bin/env python3
from pathlib import Path
import subprocess
import tempfile
root=Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory() as td:
    exe=Path(td)/'rogue-ap-list-test'
    subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror',f'-I{root / "ESP32-DIV"}',
                    str(root/'tests/firmware_logic/rogue_ap_list_test.cpp'),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('Rogue AP allowlist: toggle, persistence format, invalid data and capacity passed')
