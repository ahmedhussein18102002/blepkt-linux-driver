"""Unit-test installer safety against a synthetic source fixture (not QEMU)."""
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
class InstallerTests(unittest.TestCase):
    def test_clean_install(self):
        with tempfile.TemporaryDirectory() as tmp:
            tree=Path(tmp)
            arm=tree/"hw/arm"
            arm.mkdir(parents=True)
            (arm/"virt.c").write_text("void f() {\n    create_virtio_devices(vms);\n}\n")
            (arm/"meson.build").write_text("arm_ss.add(when: 'CONFIG_ARM_VIRT', if_true: files('virt.c'))\n")
            def git(*args):
                subprocess.run(["git","-C",tmp,*args],check=True,capture_output=True)
            git("init"); git("config","user.name","Fixture")
            git("config","user.email","fixture@example.invalid")
            git("add","."); git("commit","-m","fixture")
            git("tag","v9.2.0")
            cmd=[sys.executable,str(ROOT/"qemu/install.py"),tmp]
            (arm/"temp").touch()
            self.assertNotEqual(subprocess.run(cmd,capture_output=True).returncode,0)
            (arm/"temp").unlink()
            subprocess.run(cmd,check=True,capture_output=True)
            self.assertIn("BLEPKT_LAB_BEGIN",(arm/"virt.c").read_text())
            self.assertTrue((arm/"blepkt_model/reg_model.h").exists())
            self.assertIn("blepkt_model/reg_model.c",(arm/"meson.build").read_text())
            self.assertNotEqual(subprocess.run(cmd,capture_output=True).returncode,0)
if __name__=="__main__":
    unittest.main(verbosity=2)
