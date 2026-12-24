#!/usr/bin/env python3
# So 2 log iBoot AP (1 máy TỐT, 1 máy LỖI) -> điểm phân kỳ đầu tiên + lệch theo module.
# Dùng: python3 compare_logs.py good.txt bad.txt
import sys,re,json,os
HRE=re.compile(r'^([0-9a-f]{12,16}):(\d+)')
def load_db():
    p=os.path.join(os.path.dirname(__file__),"iboot_trace_db.json")
    m={}
    if os.path.exists(p):
        for e in json.load(open(p)):
            m[e["trace_id"]]=(e.get("source_file_guess") or "?", e["module"])
    return m
def toks(path):
    raw=open(path,'rb').read().replace(b'\x00',b' ').decode('utf-8','replace')
    out=[]
    for ln in raw.splitlines():
        ln=ln.strip(); mobj=HRE.match(ln)
        if mobj: out.append((mobj.group(1),int(mobj.group(2))))
    return out
def main():
    if len(sys.argv)<3: print("Dùng: compare_logs.py good.txt bad.txt"); return
    db=load_db()
    g=toks(sys.argv[1]); b=toks(sys.argv[2])
    def name(h): return db.get(h,("?","UNKNOWN"))
    # điểm phân kỳ đầu tiên theo chuỗi (hash:line)
    i=0
    while i<len(g) and i<len(b) and g[i]==b[i]: i+=1
    print(f"TỐT: {len(g)} trace | LỖI: {len(b)} trace | khớp {i} trace đầu")
    if i<len(b):
        h,v=b[i]; f,mod=name(h)
        print(f"\n>>> ĐIỂM PHÂN KỲ tại trace #{i}:")
        print(f"    LỖI : {h}:{v}  -> {f} [{mod}]")
        if i<len(g):
            h2,v2=g[i]; f2,m2=name(h2)
            print(f"    TỐT : {h2}:{v2}  -> {f2} [{m2}]")
        print("    => máy lỗi rẽ hướng/kẹt ở đây. Module nghi: "+mod)
    else:
        print("Máy lỗi là tiền tố của máy tốt (dừng sớm). Trace cuối máy lỗi:")
        h,v=b[-1]; f,mod=name(h); print(f"    {h}:{v} -> {f} [{mod}]")
    # lệch theo module (chỉ hash biết)
    from collections import Counter
    cg=Counter(name(h)[1] for h,_ in g); cb=Counter(name(h)[1] for h,_ in b)
    print("\nChênh lệch số trace theo module (LỖI - TỐT):")
    for mod in sorted(set(cg)|set(cb)):
        d=cb[mod]-cg[mod]
        if d: print(f"    {mod:18} {d:+d}   (tốt {cg[mod]} / lỗi {cb[mod]})")
if __name__=="__main__": main()
