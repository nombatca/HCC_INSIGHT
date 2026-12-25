import json,csv,re,html
full=json.load(open('iboot_full_db.json'))          # 117 hash + addr + auto
curated=json.load(open('iboot_verified_db.json'))   # 21 đã RE kỹ
cur={e['trace_id']:e for e in curated}
def mod_from_file(p):
    p=p.lower()
    if any(k in p for k in["dcs","ddr","dram","dcs_v2","miu"]):return "DRAM"
    if any(k in p for k in["ans2","nvme","asmi","flash_nor","nor.c","spi_flash","apfs","/fs","blockdev"]):return "NAND_ANS"
    if any(k in p for k in["display","summit","adfe","adbe","dsim","paint","dither","dcp"]):return "DISPLAY_DCP"
    if "usb" in p or "otg" in p or "dfu" in p:return "USB"
    if any(k in p for k in["image","manifest","trustcache","sep","aes","firmware","macho","kernelcache","nonce"]):return "FIRMWARE_LOADING"
    if "devicetree" in p or "/dt.c" in p:return "DEVICETREE"
    if any(k in p for k in["iboot/boot","iboot/main","iboot/upgrade","halt","/boot"]):return "KERNEL_BOOT"
    if any(k in p for k in["dialog","smc/power","/power.c","pmu","spmi"]):return "PMIC_POWER"
    if "battery" in p or "charg" in p:return "BATTERY"
    if any(k in p for k in["gpio","aic","mailbox","rtbuddy","rtkit","sart","a7iop","reconfig","nvram","syscfg","mib","mapper"]):return "CPU_EARLY_BOOT"
    return None
out=[]
for d in full:
    h=d['trace_id']; mod=None; conf=d['confidence']; src=[]
    if h in cur:                      # ưu tiên RE kỹ
        mod=cur[h]['module']; conf=cur[h]['confidence']; src.append("RE-chi-tiet")
    if (not mod or mod=="UNKNOWN") and d['ripperdoc_file']:
        mod=mod_from_file(d['ripperdoc_file']); conf="HIGH"; src.append("RipperDoc-file")
    if (not mod or mod=="UNKNOWN") and d['module']:
        mod=d['module']; conf="VERIFIED" if d['evidence_strings'] else conf; src.append("auto-string")
    out.append({"trace_id":h,"function_address":d['function_address'],"n_call_sites":d['n_call_sites'],
      "module":mod or "UNKNOWN","confidence":conf if mod else "MEDIUM","in_user_log":d['in_user_log'],
      "ripperdoc_file":d['ripperdoc_file'],"evidence":src or ["addr-only"],"evidence_strings":d['evidence_strings']})
from collections import Counter
print("Tổng:",len(out))
print("Module:",dict(Counter(o['module'] for o in out)))
print("Confidence:",dict(Counter(o['confidence'] for o in out)))
print("Có module (khác UNKNOWN):",sum(o['module']!='UNKNOWN' for o in out))
out.sort(key=lambda o:(o['module']=="UNKNOWN",-o['n_call_sites']))
json.dump(out,open('iboot_full_db.json','w'),ensure_ascii=False,indent=1)
with open('iboot_full_db.csv','w',newline='') as fp:
    w=csv.writer(fp);w.writerow(["trace_id","function_address","n_call_sites","module","confidence","in_user_log","ripperdoc_file","evidence","evidence_strings"])
    for o in out: w.writerow([o["trace_id"],o["function_address"],o["n_call_sites"],o["module"],o["confidence"],o["in_user_log"],o["ripperdoc_file"] or "","|".join(o["evidence"]),"; ".join(o["evidence_strings"])])
print("\nMẫu (có module):")
for o in [x for x in out if x['module']!='UNKNOWN'][:18]:
    print(f"  {o['trace_id']:16} {o['module']:16} {o['confidence']:8} sites={o['n_call_sites']} rd={o['ripperdoc_file'] or '-'}")
