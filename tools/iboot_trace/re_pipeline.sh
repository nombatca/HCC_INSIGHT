#!/usr/bin/env bash
# Pipeline RE iBoot (macOS/Linux). KHÔNG mã hoá với build gần đây -> giải nén + disassemble.
# Cần: python3 (urllib), công cụ lzfse (github.com/lzfse/lzfse), pip install capstone.
set -e
IDENT="${1:-iPhone17,2}"     # d94ap = iPhone 16 Pro Max
BUILD="${2:-24C101}"         # iOS build chứa iBoot mBoot-20457.62.1
OUT="${3:-/tmp/iboot_work}"; mkdir -p "$OUT"
echo "[1] Lấy URL IPSW + tải RIÊNG iBoot im4p (HTTP Range, không tải cả gói)"
python3 fetch_iboot.py "$IDENT" "$BUILD"    # liệt kê; tải im4p xem fetch_iboot.py
echo "[2] Tách payload LZFSE từ im4p rồi giải nén: lzfse -decode"
echo "    (payload 4CC 'bvx2' = LZFSE, KHÔNG có KBAG => iBoot KHÔNG mã hoá)"
echo "[3] Quét hằng số MOVZ/MOVK = trace-hash:  python3 scan3.py  -> hash_sites.json"
echo "[4] Gán module theo chuỗi rõ nghĩa cùng hàm: python3 modmap2.py -> verified_map.json"
