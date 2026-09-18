import importlib.util
from pathlib import Path
import tempfile
import unittest


spec = importlib.util.spec_from_file_location("prepare_morion_fields", Path(__file__).parents[1] / "prepare_morion_fields.py")
prepare = importlib.util.module_from_spec(spec)
spec.loader.exec_module(prepare)


class OriginalMorionContentTests(unittest.TestCase):
    def test_relocation_preserves_binary_offsets_and_other_textures(self):
        data = b"\x00header\xffField\\Forever-Fall\\old.bmp\0field/forever-fall/fire.tga\0Effect\\fire.tga\0"
        relocated = prepare.relocate(data, ".SMD")
        self.assertEqual(len(data), len(relocated))
        self.assertIn(b"Field\\morion-peace\\old.bmp", relocated)
        self.assertIn(b"field/morion-peace/fire.tga", relocated)
        self.assertTrue(relocated.startswith(b"\x00header\xff"))
        self.assertTrue(relocated.endswith(b"Effect\\fire.tga\0"))
        self.assertEqual(prepare.relocate(data, ".bmp"), data)

    def test_both_runtimes_receive_identical_content_without_replacing_release(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            old_client, old_server, client, server = [root / name for name in ("old-client", "old-server", "client", "server")]
            assets = old_client / "Field/forever-fall"
            configs = old_server / "GameServer/Field"
            assets.mkdir(parents=True)
            configs.mkdir(parents=True)
            client.mkdir()
            server.mkdir()
            original = b"SMD Stage data Ver 0.72\0field\\forever-fall\\floor.bmp\0"
            for area in prepare.AREA_NAMES:
                (assets / (area + ".smd")).write_bytes(original)
                (configs / (area.upper() + ".ase.spm")).write_bytes(b"original-spawns")
                if area != "pilai":
                    (configs / (area + ".ASE.spp")).write_bytes(b"original-starts")
            (assets / "floor.bmp").write_bytes(b"original-texture")
            (assets / "Thumbs.db").write_bytes(b"not-an-asset")
            release = client / "Field/forever-fall"
            release.mkdir(parents=True)
            (release / "pilai.smd").write_bytes(b"release-ruins")
            files = prepare.installation(old_client, old_server, client, server)
            for runtime in (client, server):
                self.assertEqual(files[runtime / "Field/morion-peace/pilai.smd"], prepare.relocate(original, ".smd"))
                self.assertNotIn(runtime / "Field/morion-peace/Thumbs.db", files)
            for path, data in files.items():
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)
            self.assertEqual(files, prepare.installation(old_client, old_server, client, server))
            self.assertEqual((release / "pilai.smd").read_bytes(), b"release-ruins")
            self.assertEqual((assets / "pilai.smd").read_bytes(), original)
            (client / "Field/morion-peace/pilai.smd").write_bytes(b"user-edit")
            with self.assertRaises(ValueError):
                prepare.installation(old_client, old_server, client, server)


if __name__ == "__main__":
    unittest.main()
