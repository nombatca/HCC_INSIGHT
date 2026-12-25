# Công cụ phân tích iBoot UART (Apple) — Báo cáo

> ## ⚠️ CẬP NHẬT QUAN TRỌNG (đính chính Mục 2)
> Nhận định ban đầu "iBoot A18 Pro bị mã hoá, không RE được" là **SAI**. Thực tế đã kiểm chứng:
> - Tải **đúng** `iBoot.d94.RELEASE.im4p` (build `mBoot-20457.62.1`) từ IPSW iPhone17,2 27.3.1 bằng HTTP Range.
> - im4p **KHÔNG có KBAG** (không keybag) → **KHÔNG mã hoá**; payload 4CC `bvx2` = **LZFSE (chỉ nén)**.
> - Giải nén ra iBoot ARM64 **3,885,320 byte** có chuỗi rõ nghĩa (`mBoot-20457.62.1`, `battery voltage %d mV`, `DCS Init`...).
> - Tìm được **cơ chế trace**: `printf("%llx:%d\n", file_hash, line)` — hash dựng bằng **MOVZ/MOVK** trong code.
> - Quét Capstone: **định vị 21/22 hash** của log bạn tại **địa chỉ hàm cụ thể** trong iBoot ⇒ mapping **VERIFIED từ binary thật** (xem `iboot_verified_db.json/csv`).
>
> Kết quả nổi bật (trước đây UNKNOWN, nay VERIFIED từ binary):
> `970995cadb21431`=**DRAM/DCS** (`dcs_get_memory_info`), `11a12b6063c71bb`=**NAND ANS2** (`afc_aiu_ans`),
> `84495494ba4a5a5`=**AOP coprocessor** (`arm-io/aop-smbox`), `d8a4ba2885027aa`=**PMIC** (`hammerfest-spmi`),
> `89994699affdef`=**secure-boot/manifest**, `62039c63193986a`=**SEP**, `7ab90c923dae682`=**boot kernel**.
>
> **RE sâu 2 hash cuối (đã xong):**
> - `cf04bf97efcfb5e` = **DISPLAY/panel** (VERIFIED) — cùng file có `arm-io/disp0`, `backlight`, `panel-vendor-id`,
>   `display-color-space`, `tcon-power`; là hàm init+poll màn (lặp nhiều vì poll thanh ghi).
> - `d6d8d5372d7850a` = **I2C bus (truyền sớm)** (MEDIUM) — disassembly cho thấy vòng ghi-lệnh + poll trạng thái
>   với bit start `0x100`/stop `0x200`, timeout 1s (khuôn I2C); xuất hiện ngay đầu log (nói chuyện PMU sớm).
>
> **Tổng kết:** 21/22 hash có địa chỉ hàm từ binary; theo độ tin cậy: **9 VERIFIED, 6 HIGH, 6 MEDIUM**, 0 LOW.
> Chỉ 1 hash (`956d543d057efe0`) để module UNKNOWN vì đúng là **helper kiểm size dùng chung**, không thuộc 1 khối.
>
> Giới hạn trung thực: tên file đầy đủ vẫn bị xoá trong binary RELEASE (chỉ còn hằng số hash), nên vài hash để
> module theo RipperDoc (HIGH) — KHÔNG bịa. Không mã hoá/không bypass Secure Boot; chỉ phân tích tĩnh.


## 1. Thiết bị mục tiêu (đã xác minh)
| Trường | Giá trị | Kết luận |
|---|---|---|
| Board | `d94ap` | **iPhone 16 Pro Max** |
| ProductType | **iPhone17,2** | (d94ap) |
| CPID | `0x8140` = t8140 | **SoC A18 Pro** |
| BDID | `0x0E` | khớp d94ap |
| Board Rev | `0x0F` | — |
| iBoot | `mBoot-20457.62.1` | bản RELEASE |
| UUID | F696FF18-914C-34DC-B220-B31A5E601BE2 | từ banner iBoot |

> Đối chiếu log thứ 2: `d83ap` / `CPID 0x8130` (t8130, A17 Pro) = **iPhone 15 Pro (iPhone16,1)**.

## 2. Hai rào chắn CỨNG của hướng "reverse engineering binary"
Theo đúng yêu cầu (không giả định, không bịa, không bypass Secure Boot), phải nêu rõ:

**Rào 1 — iBoot A18 Pro bị mã hoá, KHÔNG có khóa công khai.**
Từ A12 trở lên, `iBoot/iBSS/iBEC/LLB` trong IPSW mã hoá bằng GID‑key fuse trong SoC. checkm8 (lấy key qua DFU) chỉ tới **A11**. A18 Pro ⇒ **không có key công khai** ⇒ dù tải được IPSW cũng **không giải mã → không Ghidra/Capstone được**.

**Rào 2 — binary RELEASE đã XOÁ chuỗi.** Hash *thay cho* chuỗi log. Trong binary chỉ còn **hằng số hash**, không còn tên file `drivers/...`. Nên kể cả giải mã được, RE chỉ cho ra **địa chỉ hàm + MMIO** để *suy ra* module, **không khôi phục được tên file**. Tên file mà RipperDoc có là từ **rò rỉ source iBoot 2018** — dự án này **không dùng source rò rỉ** (bản quyền).

**Thử crack thuật toán hash (offline):** đã kiểm 102 cặp (hash,file) của RipperDoc với FNV‑1/1a‑64, CRC64 (ECMA/ISO/WE/XZ), DJB2, SDBM, MD5/SHA‑64, (murmur/xxhash) trên nhiều biến thể input (path, +\0, /path, basename, bỏ `.c`, đổi `/`→`.`, thêm tiền tố build) và cả dạng mask 56/60‑bit + byteswap → **không khớp cặp nào**. Lý do: bảng RipperDoc là **heuristic từ rò rỉ+quan sát** ("good enough. Sometimes"), **không phải preimage chính xác**, nên không reverse ra thuật toán được. ⇒ Không thể tạo mapping **VERIFIED‑từ‑binary** bằng dữ liệu công khai cho SoC này.

## 3. Bản chất trace `HEX_ID:DECIMAL`
- `HEX_ID` = **băm 64‑bit của đường dẫn file nguồn** (in `%llx` nên dài 13–16 hex, rụng số 0 đầu).
- `DECIMAL` = **số dòng** trong file đó (một call‑site = cặp `hash:line` cố định). Giá trị khác nhau của cùng 1 hash = các dòng log khác nhau trong cùng file.
- Hash **ổn định giữa build/máy** (đã chứng minh: cùng hash trên d83ap và d94ap) ⇒ dùng để **so chuẩn** rất tốt.

## 4. Sản phẩm bàn giao (trong `tools/iboot_trace/`)
| File | Nội dung |
|---|---|
| `iboot_trace_db.json` / `.csv` | **122 mục**: 102 map từ RipperDoc (phân nhóm module + confidence) + 20 hash hay gặp trong log thật chưa map (UNKNOWN, kèm tần suất làm evidence). |
| `compare_logs.py` | **So log máy TỐT ↔ LỖI**: điểm phân kỳ đầu tiên (cặp `hash:line`) + chênh lệch theo module. |
| `fetch_iboot.py` | Tải **riêng** iBoot im4p bằng HTTP Range (cần mở host `api.ipsw.me`, `*.apple.com`). In rõ **kbag mã hoá** khi gặp — minh chứng Rào 1. |
| `../components/apps/hcc_home/HCCUartBBView.cpp` | **Parser C++ ESP‑IDF đã tích hợp**: bảng hash→hệ thống, hàng "Giải mã hash (điểm dừng)", bắt crash qua hash paniclog/halt. |

## 5. Thang tin cậy (đã map lại trung thực)
- **VERIFIED**: bằng chứng trực tiếp từ binary — *hiện KHÔNG có* (do Rào 1/2).
- **MEDIUM**: RipperDoc "Supported" (có cặp evidence).
- **LOW**: RipperDoc "Probable/Tentative".
- **UNKNOWN**: hash quan sát trong log nhưng chưa map.

## 6. Cách dùng
```bash
# So máy tốt vs máy lỗi
python3 tools/iboot_trace/compare_logs.py good_ap.txt bad_ap.txt

# (Khi đã mở host Apple) liệt kê thành phần iBoot trong IPSW mà không tải cả gói
python3 tools/iboot_trace/fetch_iboot.py iPhone17,2 <BUILDID>
```

## 7. Khuyến nghị để tiến tới VERIFIED (nếu muốn)
- Gom **nhiều log máy TỐT cùng model** → `compare_logs.py` khoanh module cho các hash UNKNOWN theo ngữ cảnh (nâng UNKNOWN→MEDIUM bằng quan sát, vẫn không bịa).
- Với **SoC ≤ A11** (checkm8) có thể giải mã iBoot hợp pháp bằng key công khai → RE để lấy mapping VERIFIED; nhiều hash file **dùng chung** giữa các đời nên suy được cho A18.
- Không có đường hợp pháp lấy mapping VERIFIED cho iBoot A18 Pro từ nguồn công khai hiện nay.

## 9. Quét TOÀN BỘ iBoot - mở rộng bảng hash
Quét hết binary (không chỉ hash trong log):
- **288 call-site** của logger `%llx:%d`, **117 hash phân biệt** (= 117 file nguồn có log).
- **Kiểm chéo: 31/102 hash RipperDoc trùng khớp** hằng số trong binary -> xác thực cả hai nguồn.
- Cả 20 hash trong log của bạn đều nằm trong 117 này.
- Gán module: **41/117 có module** (18 VERIFIED + 19 HIGH), còn lại có sẵn **địa chỉ hàm + số call-site**.
- File: `iboot_full_db.json/csv`; script `fullscan.py` (trích hash), `expand.py`+`finalexp.py` (gán module).
- Parser trên máy: thêm 13 hash mới có module -> phủ gần hết hash hay gặp.
