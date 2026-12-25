import capstone,json,re,html
from capstone import arm64
raw=open('/tmp/iboot_d94.bin','rb').read(); STR0=0x2b0000
md=capstone.Cs(capstone.CS_ARCH_ARM64,capstone.CS_MODE_LITTLE_ENDIAN); md.detail=True
sites=json.load(open('all_hash_sites.json'))
def cstr(o):
    e=raw.find(b'\x00',o); s=raw[o:e]
    return s.decode('ascii') if 3<=len(s)<=70 and all(32<=c<127 for c in s) else None
def fstart(site):
    for b in range(0,0x1200,4):
        o=site-b
        if o<0: break
        ins=list(md.disasm(raw[o:o+4],o))
        if ins and (ins[0].mnemonic=="pacibsp" or (ins[0].mnemonic=="stp" and "x29" in ins[0].op_str and "x30" in ins[0].op_str)):
            return o
    return site-0x80
def strings_func(site):
    fs=fstart(site); out=[];adrp={}
    for insn in md.disasm(raw[fs:site+0x40],fs):
        m=insn.mnemonic;ops=insn.operands
        if m=="ret": 
            if insn.address>site: break
        if m=="adrp" and ops: adrp[insn.reg_name(ops[0].reg)]=ops[1].imm
        elif m=="add" and len(ops)==3 and ops[2].type==arm64.ARM64_OP_IMM:
            rn=insn.reg_name(ops[1].reg)
            if insn.reg_name(ops[0].reg)==rn and rn in adrp:
                t=adrp[rn]+ops[2].imm
                if STR0<=t<len(raw):
                    s=cstr(t)
                    if s and '%llx:%d' not in s: out.append(s)
    return list(dict.fromkeys(out))
RULES=[("DRAM",["dcs_","ddr","dram"," rank","amc","mcu","memory_info","dcs "]),
 ("NAND_ANS",["ans2","nand","nvme","asmi","ppn","apfs","afc_aiu","blockdev"]),
 ("DISPLAY_DCP",["disp0","dcp","summit","adfe","adbe","mipi","dsi","backlight","panel","tcon","color-space","luminance"]),
 ("USB",["usb","dfu","otg","xhci","synopsys","cdc_","typec","hpm"]),
 ("FIRMWARE_LOADING",["img4","image4","manifest","secure-boot","-hashes","sep/","sepfw","trustcache","macho","kernelcache","aptk","seal","trst"]),
 ("BATTERY",["batter","charg","gauge","fuel","vbatt"]),
 ("PMIC_POWER",["pmu","pmic"," smc","voltage","rail","dialog","hammerfest","dcvrr","llc-","spmi","buck"," ldo"]),
 ("DEVICETREE",["devicetree","dt-path","fdt"," dtre","/chosen"]),
 ("CPU_EARLY_BOOT",["gpio","aic","mailbox","rtkit","rtbuddy"," iop","pmgr","reconfig","sart","nvram","syscfg","mib","smbox","clock","aop","use-table-div","tunable"]),
 ("KERNEL_BOOT",["/boot","boot-path","kernel","xnu","handoff","jump","boot-command","breadcrumb","-boot-"])]
def classify(strs):
    blob=" ".join(strs).lower()
    for mod,kws in RULES:
        if any(k in blob for k in kws): return mod
    return "UNKNOWN"
# RipperDoc
rd={}
t=open('/tmp/ripperdoc.html',encoding='utf-8',errors='replace').read()
for r in re.findall(r'(?is)<tr>(.*?)</tr>',t):
    c=[html.unescape(re.sub(r'(?is)<[^>]+>',' ',x)).strip() for x in re.findall(r'(?is)<td.*?>(.*?)</td>',r)]
    if len(c)>=2 and re.fullmatch(r'[0-9a-f]{12,16}',c[0]): rd[c[0]]=c[1]
log_hashes=set(json.load(open('hash_sites.json')).keys())
db=[]; match_rd=0
for h,addrs in sites.items():
    strs=strings_func(addrs[0])
    mod=classify(strs)
    in_rd=h in rd; 
    if in_rd: match_rd+=1
    conf="VERIFIED" if mod!="UNKNOWN" else ("HIGH" if in_rd else "MEDIUM")
    db.append({"trace_id":h,"function_address":hex(addrs[0]),"n_call_sites":len(addrs),
      "module":mod if mod!="UNKNOWN" else (None),"ripperdoc_file":rd.get(h),
      "in_user_log":h in log_hashes,"confidence":conf,"evidence_strings":strs[:4]})
from collections import Counter
print(f"Tổng hash: {len(db)} | khớp RipperDoc: {match_rd}/{len(rd)} của họ | có trong log bạn: {sum(d['in_user_log'] for d in db)}")
print("Module:",dict(Counter(d['module'] or 'UNKNOWN' for d in db)))
print("Confidence:",dict(Counter(d['confidence'] for d in db)))
db.sort(key=lambda d:(-d['n_call_sites']))
json.dump(db,open('iboot_full_db.json','w'),ensure_ascii=False,indent=1)
import csv
with open('iboot_full_db.csv','w',newline='') as fp:
    w=csv.writer(fp);w.writerow(["trace_id","function_address","n_call_sites","module","confidence","in_user_log","ripperdoc_file","evidence_strings"])
    for d in db: w.writerow([d["trace_id"],d["function_address"],d["n_call_sites"],d["module"] or "",d["confidence"],d["in_user_log"],d["ripperdoc_file"] or "","; ".join(d["evidence_strings"])])
print("\n20 hash nhiều call-site nhất:")
for d in db[:20]: print(f"  {d['trace_id']:16} sites={d['n_call_sites']} {d['module'] or '?':15} {d['evidence_strings'][:2]}")
