from pathlib import Path


root = Path(__file__).resolve().parents[1]
header = (root / "components/apps/hcc_home/HCCRffe.hpp").read_text(encoding="utf-8")
source = (root / "components/apps/hcc_home/HCCRffe.cpp").read_text(encoding="utf-8")
view = (root / "components/apps/hcc_home/HCCSpmiView.cpp").read_text(encoding="utf-8")

assert "ldo[21][2]" in header
assert "ldo_ok[21][2]" in header
assert "ldo_read_ok" in header
assert "for (int ldo = 0; ldo < 21; ++ldo)" in source
assert "(uint16_t)(base + 0x60)" in source
assert "(uint16_t)(base + 0x61)" in source
assert "CHI TIẾT SID / LDO" in view
assert "0x7060" not in view  # Address is constructed from the 21-row block formula.
assert "kLdoVoltage" in view
assert "0.624 V" in view
assert "UIM1 1.8/3.0 V" in view
assert "UIM2 1.8/3.0 V" in view

source = (root / "components/apps/hcc_home/HCCRffe.cpp").read_text(encoding="utf-8")
assert "r.r0 == 0xFF && r.long_ok" in source
assert "0x0100..=FF" in source
assert "readRegLong(sid, 0x0100, ext2, 6)" in source
assert "không ổn định" in source
assert "2 lần liên tiếp" in source

print("PASS: SPMI scanner rebuilt with 21 BBPMU LDO rows")
