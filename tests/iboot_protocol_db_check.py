from pathlib import Path


root = Path(__file__).resolve().parents[1]
source = (root / "components/apps/hcc_home/HCCUartBBView.cpp").read_text(encoding="utf-8")

required = (
    'Giao thức / bus',
    'I2C',
    'SPMI',
    'PMIC',
    'DCS/DRAM',
    'ANS/NAND',
    'SPI-NOR',
    'DCP/màn',
    'RTKit/AOP',
    'USB/DFU',
    'UART',
    'GPIO',
    'iboot/trace/iboot_verified_db.json',
)
for text in required:
    assert text in source

assert 'addRow(r, "Giao thức / bus"' in source
assert 'ST_PASS' in source

print('PASS: iBoot protocol/bus runtime mapping')
