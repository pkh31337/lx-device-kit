# SPDX-License-Identifier: Apache-2.0
"""ESP-IDF's own Python and COM ports. No host compiler or WSL required."""
import os
from pathlib import Path
import re
import subprocess
import sys


def idf_command():
    home = Path(os.environ.get("IDF_PATH", ""))
    tool = home / "tools" / "idf.py"
    if not home.is_absolute() or not tool.is_file():
        raise ValueError("Open ESP-IDF 5.5.6 PowerShell or activate ESP-IDF first.")
    env = os.environ.get("IDF_PYTHON_ENV_PATH")
    python = Path(env) / ("Scripts/python.exe" if os.name == "nt" else "bin/python") if env else Path(sys.executable)
    if not python.is_file():
        raise ValueError("ESP-IDF Python not found. Reopen ESP-IDF PowerShell.")
    return [str(python), str(tool)]


def port_name(value):
    if not re.fullmatch(r"COM[1-9][0-9]{0,3}", value.upper()):
        raise ValueError("Enter the COM number shown for your USB board, for example COM7.")
    return value.upper()


def install(out, port, *, ask=input, run=subprocess.run):
    """Only called after a fresh, verified build. Never take flash args from a file."""
    port = port_name(port)
    cmd = [idf_command()[0], "-m", "esptool", "--chip", "esp32s3", "-p", port]
    def inspect(*args):
        return run(cmd + list(args), cwd=out, check=True, timeout=45, stdout=subprocess.PIPE,
                   stderr=subprocess.STDOUT).stdout.decode("utf-8", "replace")
    security = inspect("--no-stub", "get_security_info")
    if not {"Secure Boot: Disabled", "Flash Encryption: Disabled"} <= set(security.splitlines()):
        raise ValueError("Protection active or unknown. No installation.")
    if "Detected flash size: 16MB" not in inspect("flash_id").splitlines():
        raise ValueError("Expected a 16 MB ESP32-S3. Nothing written.")
    print("ESP32-S3 / 16 MB / " + port)
    print("Only for your spare DevKitC-1 v1.1 N16R8. Replaces bootloader, partition table and app.")
    print("전용 실습 보드인지 확인하세요. 기존 부트로더, 파티션 표, 프로그램을 덮어씁니다.")
    if ask("Type INSTALL " + port + " to write, Enter to cancel: ") != "INSTALL " + port:
        raise ValueError("Cancelled before writing.")
    run(cmd + ["-b", "460800", "write_flash", "0x0", "bootloader/bootloader.bin",
               "0x8000", "partition_table/partition-table.bin", "0x10000", "lx_starter.bin"],
        cwd=out, check=True)
    print("Installed. Open the serial console at 115200 baud on " + port + ".")


def console(port):
    """Use ESP-IDF's serial terminal, independent of the build directory."""
    subprocess.run([idf_command()[0], "-m", "serial.tools.miniterm", port_name(port), "115200",
                    "--eol", "LF", "--echo"], check=True)
