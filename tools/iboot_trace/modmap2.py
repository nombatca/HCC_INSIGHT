import capstone,json
from capstone import arm64
raw=open('/tmp/iboot_d94.bin','rb').read()
STR0=0x2b0000
md=capstone.Cs(capstone.CS_ARCH_ARM64,capstone.CS_MODE_LITTLE_ENDIAN); md.detail=True
sites=json.load(open('hash_sites.json'))
def cstr(off):
    e=raw.find(b'\x00',off); s=raw[off:e]
    if 3<=len(s)<=60 and all(32<=c<127 for c in s): return s.decode('ascii')
    return None
def func_start(site):
    # ARM64 fixed 4B; lùi tìm prologue gần nhất
    a=site
    for back in range(0, 0x900, 4):
        off=site-back
        if off<0: break
        ins=list(md.disasm(raw[off:off+4],off))
        if not ins: continue
        i=ins[0]; m=i.mnemonic
        if m=="pacibsp": return off
        if m=="stp" and "x29" in i.op_str and "x30" in i.op_str: return off
        if m=="sub" and i.op_str.startswith("sp, sp,"): return off
    return site-0x200
def strings_in(a,b):
    adrp={}; out=[]
    for insn in md.disasm(raw[a:b],a):
        m=insn.mnemonic; ops=insn.operands
        if m=="ret": break
        if m=="adrp" and ops: adrp[insn.reg_name(ops[0].reg)]=ops[1].imm
        elif m=="add" and len(ops)==3 and ops[2].type==arm64.ARM64_OP_IMM:
            rn=insn.reg_name(ops[1].reg)
            if insn.reg_name(ops[0].reg)==rn and rn in adrp:
                t=adrp[rn]+ops[2].imm
                if STR0<=t<len(raw):
                    s=cstr(t)
                    if s and '%llx:%d' not in s: out.append(s)
    return out
# phân loại theo token ƯU TIÊN (đặc hiệu trước)
RULES=[("DRAM",["dcs_","dcs ","ddr","dram","rank","mcu","amc","dcs_get","dcs_set","memory_info"]),
 ("NAND_ANS",["ans2","ans ","nand","nvme","asmi","ppn","apfs","blockdev","afc_aiu"]),
 ("DISPLAY_DCP",["dcp","summit","adfe","adbe","mipi","dsi","backlight","panel","disp0","paint"]),
 ("USB",["usb","dfu","otg","xhci","synopsys","cdc_"]),
 ("FIRMWARE_LOADING",["img4","image4","manifest","secure-boot","sep","trustcache","macho","kernelcache","-hashes"]),
 ("BATTERY",["batter","charg","gauge","fuel"]),
 ("PMIC_POWER",["pmu","pmic","smc","voltage","rail"," ldo","buck","dialog","power","dcvrr","llc-"]),
 ("DEVICETREE",["devicetree","dt-path","fdt"," dtre"]),
 ("CPU_EARLY_BOOT",["gpio","aic","mailbox","rtkit","rtbuddy","iop","pmgr","reconfig","sart","nvram","syscfg","mib ","smbox","clock"]),
 ("KERNEL_BOOT",["/boot","boot-path","kernel","xnu","handoff","jump","boot-command","breadcrumb"])]
def classify(strs):
    blob=" ".join(strs).lower()
    for mod,kws in RULES:
        if any(k in blob for k in kws): return mod
    return "UNKNOWN"
# RipperDoc fallback
rd={}
import re,html
t=open('/tmp/ripperdoc.html',encoding='utf-8',errors='replace').read()
for r in re.findall(r'(?is)<tr>(.*?)</tr>',t):
    c=[html.unescape(re.sub(r'(?is)<[^>]+>',' ',x)).strip() for x in re.findall(r'(?is)<td.*?>(.*?)</td>',r)]
    if len(c)>=2 and re.fullmatch(r'[0-9a-f]{12,16}',c[0]): rd[c[0]]=c[1]
out={}
for h,addrs in sites.items():
    strs=[]
    for a in addrs[:3]:
        fs=func_start(a); strs+=strings_in(fs,a+0x40)
    uniq=list(dict.fromkeys(strs))
    mod=classify(uniq)
    conf="VERIFIED" if mod!="UNKNOWN" else ("HIGH" if h in rd else "MEDIUM")
    out[h]={"module":mod,"function_address":hex(addrs[0]),"n_sites":len(addrs),
            "ripperdoc_file":rd.get(h),"evidence_strings":uniq[:5],"confidence":conf}
    print(f"{h:16} [{mod:15}] conf={conf:8} @{hex(addrs[0])} rd={rd.get(h,'-')}")
    if uniq[:3]: print(f"                 ev: {uniq[:3]}")
json.dump(out,open('verified_map.json','w'),ensure_ascii=False,indent=1)
print("\n-> verified_map.json")
