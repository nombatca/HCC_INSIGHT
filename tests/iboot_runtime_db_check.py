import json
from pathlib import Path


root = Path(__file__).resolve().parents[1]
source = (root / "components/apps/hcc_home/HCCUartBBView.cpp").read_text(encoding="utf-8")
database = root / "tools/iboot_trace/iboot_verified_db.json"
log = Path(
    "/Users/hcctrainning/.copilot/workspaces/"
    "c481f1d5-4d9b-4fdb-9d87-1554fd6ea7f7/attachments/"
    "637c1091-07e4-4501-94cf-559cf5ef6255-bblog_009.txt"
)

assert "loadIbootVerifiedDb" in source
assert "iboot/trace/iboot_verified_db.json" in source
assert "sDynamicIbootNames" in source

rows = json.loads(database.read_text(encoding="utf-8"))
assert isinstance(rows, list)
assert len(rows) >= 20
ids = {row["trace_id"] for row in rows}
assert "970995cadb21431" in ids
assert "d6d8d5372d7850a" in ids
assert "cf04bf97efcfb5e" in ids

text = log.read_text(encoding="utf-8", errors="replace")
assert "mBoot-20457.62.1" in text
assert "Board 0xe (d94ap)/Rev 0xf" in text
assert "d6d8d5372d7850a:40" in text

air_log = Path(
    "/Users/hcctrainning/.copilot/workspaces/"
    "c481f1d5-4d9b-4fdb-9d87-1554fd6ea7f7/attachments/"
    "1a6c7183-0794-492d-8f3b-e747b0162104-bblog_010.txt"
)
air_text = air_log.read_text(encoding="utf-8", errors="replace")
assert "Board 0xa (d23ap)/Rev 0xf" in air_text
assert "CPID:8150" in air_text
assert 'strcmp(bcode, "23ap") == 0' in source
assert 'model = "iPhone Air"' in source
assert 'model = "iPhone 17 series"' in source
for board, model in (
    ("v57ap", "iPhone 17"),
    ("v53ap", "iPhone 17 Pro"),
    ("v54ap", "iPhone 17 Pro Max"),
    ("v159ap", "iPhone 17e"),
):
    assert f'strcmp(boardFull, "{board}") == 0' in source
    assert f'model = "{model}"' in source

for board, model in (
    ("v63ap", "iPhone 18 Pro"),
    ("v64ap", "iPhone 18 Pro Max"),
    ("v64sap", "iPhone 18 Pro Max"),
    ("v68ap", "iPhone Duo"),
):
    assert f'strcmp(boardFull, "{board}") == 0' in source
    assert f'model = "{model}"' in source
assert 'strcmp(cpid, "8160") == 0' in source
assert 'model = "iPhone 18 series"' in source
assert 'model = "iPhone 18"' in source
assert 'model = "iPhone 18e"' in source
assert 'model = "iPhone Air 2"' in source

uart_view = root / "components/apps/hcc_home/HCCUartBBView.cpp"
uart_source = uart_view.read_text(encoding="utf-8")
assert "(TXD, FROM BB) nối SDATA(GPIO%d)" in uart_source
assert "(RXD, TO BB) nối SCLK(GPIO2)" in uart_source

print("PASS: iBoot SD runtime database wiring and iPhone 17/18 replay fixture")
