import json
import re
from pathlib import Path


root = Path(__file__).resolve().parents[1]
map_path = root / "tools/iboot_trace/iboot_d23_hash_map.json"
log_path = Path(
    "/Users/hcctrainning/.copilot/workspaces/"
    "c481f1d5-4d9b-4fdb-9d87-1554fd6ea7f7/attachments/"
    "1a6c7183-0794-492d-8f3b-e747b0162104-bblog_010.txt"
)

data = json.loads(map_path.read_text(encoding="utf-8"))
assert data["schema_version"] == 1
assert data["product_type"] == "iPhone18,4"
assert data["board"] == "d23ap"
assert data["iboot_build"] == "mBoot-20457.62.1"
assert len(data["hashes"]) == 50

mapped = {entry["hash"]: entry for entry in data["hashes"]}
assert len(mapped) == 50
assert all(entry["binary_present"] is True for entry in mapped.values())
assert all(entry["source_path_status"] in ("external_reference", "unknown") for entry in mapped.values())

text = log_path.read_text(encoding="utf-8", errors="replace")
seen = set()
pairs = 0
for line in text.splitlines():
    match = re.match(r"^([0-9a-f]{12,16}):(\d+)", line.strip())
    if match:
        seen.add(match.group(1))
        pairs += 1

assert pairs == 294
assert seen <= set(mapped)

print("PASS: D23 iPhone Air hash map schema and 50/50 replay coverage")
