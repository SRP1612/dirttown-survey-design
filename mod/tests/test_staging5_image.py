"""Synthetic byte ranges only. No executable or Steam files required."""
import runpy
from pathlib import Path
import unittest

profile = runpy.run_path(str(Path(__file__).with_name("staging5_image.py")))


class StagingImage(unittest.TestCase):
    def test_truncated_or_foreign_image(self):
        for data, error in ((b"", "size"), (b"MZ" + bytes(profile["SIZE"] - 2), "PE header")):
            with self.assertRaisesRegex(ValueError, error):
                profile["examine"](data)

    def test_each_published_range_is_required(self):
        # Construct the fixture independently of the decoded call displacements and RIP references.
        records = {
            0xE514A4: "e8a72fe0ff",
            0xE54317: "e83401e0ff",
            0x92498D: "e80e2cfeff",
            0x924A18: "e883c43300",
            0x1718A90: "488b0531d29400488b09838858200000024889887c200000",
            0x176ACCE: "488b156bb08f004889cbb9602d0000ff15b5bf3e00",
        }
        records.update(profile["CODE"].values())
        raw = {rva: bytes.fromhex(pattern) for rva, pattern in records.items()}
        def read(rva, n):
            self.assertEqual(len(raw[rva]), n)
            return raw[rva]
        profile["contract"](read)
        for address, data in raw.items():
            with self.subTest(address=hex(address)):
                raw[address] = data[:-1] + bytes([data[-1] ^ 1])
                with self.assertRaises(ValueError):
                    profile["contract"](read)
                raw[address] = data


if __name__ == "__main__":
    unittest.main()
