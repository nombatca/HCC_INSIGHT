import capstone,json
from capstone import arm64
raw=open('/tmp/iboot_d94.bin','rb').read()
CODE_END=2840000
md=capstone.Cs(capstone.CS_ARCH_ARM64,capstone.CS_MODE_LITTLE_ENDIAN); md.detail=True
targets={int(h,16):h for h in ["cf04bf97efcfb5e","d6d8d5372d7850a","970995cadb21431",
 "956d543d057efe0","af714dbce4d39c3","6e26078e119d4f2","84495494ba4a5a5","382b60ab9c8d005",
 "4fbf8fe65e3b7c6","b5255f381ca81f9","8d3ff3cd3759614","3974bfd3d441da3","7ab90c923dae682",
 "a3ca66f2d546829","e51893b627f0e6e","11a12b6063c71bb","62039c63193986a","89994699affdef",
 "d8a4ba2885027aa","3d8efc6452c6cc3","9d3861cf3bd3cd0","490dd6a1de0c147"]}
allsites={}  # value(any)->[addr]  chỉ giữ value khả nghi (>=1<<32)
pend={}; pos=0; total=0
while pos<CODE_END:
    got=False
    for insn in md.disasm(raw[pos:CODE_END],pos):
        got=True; total+=1; m=insn.mnemonic; ops=insn.operands
        is_movz = (m=="movz") or (m=="mov" and len(ops)==2 and ops[1].type==arm64.ARM64_OP_IMM)
        if is_movz:
            rd=insn.reg_name(ops[0].reg); imm=ops[1].imm
            sh=ops[1].shift.value if ops[1].shift.type else 0
            pend[rd]=[(imm<<sh)&((1<<64)-1), insn.address]
        elif m=="movk":
            rd=insn.reg_name(ops[0].reg)
            if rd in pend:
                imm=ops[1].imm; sh=ops[1].shift.value if ops[1].shift.type else 0
                pend[rd][0]|=(imm<<sh)&((1<<64)-1)
                v=pend[rd][0]
                if v in targets: allsites.setdefault(v,[]).append(pend[rd][1])
        else:
            pend.clear()
        pos=insn.address+insn.size
    if not got: pos+=4; pend.clear()
print("Quét",total,"lệnh.")
hit=0
for v,h in sorted(targets.items(),key=lambda x:x[1]):
    if v in allsites:
        hit+=1; a=sorted(set(allsites[v])); print(f"  OK {h:16} x{len(a):<3} vd @0x{a[0]:06x}")
    else:
        print(f"  -- {h:16} (không thấy)")
print(f"\nKhớp {hit}/{len(targets)}")
json.dump({targets[v]:sorted(set(a)) for v,a in allsites.items()},open('hash_sites.json','w'),indent=1)
