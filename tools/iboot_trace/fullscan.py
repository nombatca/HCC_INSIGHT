import capstone,json
from capstone import arm64
raw=open('/tmp/iboot_d94.bin','rb').read(); CODE_END=2840000
F=raw.find(b"%llx:%d\n")
md=capstone.Cs(capstone.CS_ARCH_ARM64,capstone.CS_MODE_LITTLE_ENDIAN); md.detail=True
# 1) mọi địa chỉ ADD tham chiếu format F
refs=[]; adrp={}; pos=0
while pos<CODE_END:
    got=False
    for insn in md.disasm(raw[pos:CODE_END],pos):
        got=True;m=insn.mnemonic;ops=insn.operands
        if m=="adrp" and ops: adrp[insn.reg_name(ops[0].reg)]=ops[1].imm
        elif m=="add" and len(ops)==3 and ops[2].type==arm64.ARM64_OP_IMM:
            rn=insn.reg_name(ops[1].reg)
            if insn.reg_name(ops[0].reg)==rn and rn in adrp and adrp[rn]+ops[2].imm==F:
                refs.append(insn.address)
        pos=insn.address+insn.size
    if not got: pos+=4
print("Số call-site logger (%llx:%d):",len(refs))
# 2) với mỗi ref, lùi tìm 'stp Xr,Xs,[sp]' gần nhất -> Xr; rồi hằng số MOVZ/MOVK của Xr trong cửa sổ
def hash_before(a):
    w0=a-0x70
    consts={}; stp_reg=None; stp_line=None
    for insn in md.disasm(raw[w0:a+4],w0):
        m=insn.mnemonic;ops=insn.operands
        if (m in("mov","movz")) and len(ops)==2 and ops[1].type==arm64.ARM64_OP_IMM:
            rd=insn.reg_name(ops[0].reg);sh=ops[1].shift.value if ops[1].shift.type else 0
            consts[rd]=(ops[1].imm<<sh)&((1<<64)-1)
        elif m=="movk":
            rd=insn.reg_name(ops[0].reg);sh=ops[1].shift.value if ops[1].shift.type else 0
            consts[rd]=consts.get(rd,0)|((ops[1].imm<<sh)&((1<<64)-1))
        elif m=="stp" and "[sp" in insn.op_str:
            stp_reg=insn.reg_name(ops[0].reg)
    if stp_reg and stp_reg in consts: return consts[stp_reg]
    return None
hashes={}
for a in refs:
    v=hash_before(a)
    if v and v< (1<<60) and v>0xffff:  # giống dạng hash 13-15 hex
        hashes.setdefault(v,[]).append(a)
print("Số hash phân biệt:",len(hashes))
json.dump({("%x"%v):sorted(set(a)) for v,a in hashes.items()}, open('all_hash_sites.json','w'))
# phân bố số site
import statistics
sc=sorted((len(a) for a in hashes.values()),reverse=True)
print("Top site-count:",sc[:10])
