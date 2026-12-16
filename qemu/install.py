"""Install into a disposable, clean QEMU v9.2.0 Git checkout, never auto-clone."""
import argparse
import shutil
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("qemu_tree", type=Path)
    args = parser.parse_args()
    tree = args.qemu_tree.resolve()
    def git(*cmd):
        return subprocess.check_output(["git", "-C", str(tree), *cmd], text=True).strip()
    if git("describe", "--tags", "--exact-match") != "v9.2.0":
        raise SystemExit("Use a clean checkout exactly at tag v9.2.0")
    if git("status", "--porcelain"):
        raise SystemExit("Refusing to edit a dirty QEMU checkout")
    arm = tree / "hw/arm"
    virt = arm / "virt.c"
    meson = arm / "meson.build"
    source = virt.read_text()
    anchor = "    create_virtio_devices(vms);"
    if source.count(anchor) != 1:
        raise SystemExit("Expected virt.c insertion site not found; inspect source")
    if not ("arm_ss" in meson.read_text() and "CONFIG_ARM_VIRT" in meson.read_text()):
        raise SystemExit("Expected arm build configuration not found")
    # Validate no collisions with existing literal address / SPI assignment.
    if "0x0b000000" in source.lower():
        raise SystemExit("MMIO base already mentioned; choose a free aperture")
    model = arm / "blepkt_model"
    if model.exists() or (arm / "blepkt.c").exists():
        raise SystemExit("Device files already exist")
    model.mkdir()
    for name in ("ble_bits.h", "ble_bits.c", "reg_model.h", "reg_model.c"):
        shutil.copy(ROOT / "model" / name, model / name)
    shutil.copy(ROOT / "include/blepkt_regs.h", model / "blepkt_regs.h")
    shutil.copy(ROOT / "qemu/blepkt.c", arm / "blepkt.c")
    # QEMU requires qemu/osdep.h first in each translation unit.
    for c in ("ble_bits.c", "reg_model.c"):
        file = model / c
        file.write_text('#include "qemu/osdep.h"\n' + file.read_text())
    virt.write_text(source.replace(anchor, (ROOT/"qemu/virt-insert.c").read_text()+anchor))
    with meson.open("a") as f:
        f.write("\narm_ss.add(when: 'CONFIG_ARM_VIRT', if_true: files('blepkt.c', "
                "'blepkt_model/ble_bits.c', 'blepkt_model/reg_model.c'))\n")
    print("Installed local board extension. Review git diff and new files before building.")
if __name__ == "__main__":
    main()
