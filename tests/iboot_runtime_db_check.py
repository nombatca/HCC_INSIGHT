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

print("PASS: iBoot SD runtime database wiring and D94AP replay fixture")
