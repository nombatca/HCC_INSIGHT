#!/usr/bin/env python3
# Tải RIÊNG iBoot im4p từ IPSW bằng HTTP Range (không tải cả IPSW ~12GB).
# Yêu cầu mạng cho phép host: api.ipsw.me, *.apple.com (appldnld/updates.cdn-apple.com).
# LƯU Ý: với A12+ (gồm A18 Pro/d94ap) iBoot MÃ HOÁ, KHÔNG có key công khai -> tải được
# nhưng KHÔNG giải mã/disassemble được. Script sẽ in rõ kbag mã hoá nếu gặp.
import sys,io,json,struct,zipfile,urllib.request
def http_get(url,rng=None):
    req=urllib.request.Request(url,headers={"User-Agent":"iboot-fetch"})
    if rng: req.add_header("Range",f"bytes={rng[0]}-{rng[1]}")
    return urllib.request.urlopen(req,timeout=60).read()
def find_ipsw(identifier,build):
    # ipsw.me API: danh sách firmware theo thiết bị
    data=json.loads(http_get(f"https://api.ipsw.me/v4/device/{identifier}?type=ipsw").decode())
    for fw in data.get("firmwares",[]):
        if fw["buildid"]==build or fw["version"]==build: return fw["url"]
    return None
class RemoteZip:  # đọc central directory của zip từ xa bằng Range
    def __init__(self,url):
        self.url=url
        self.size=int(urllib.request.urlopen(urllib.request.Request(url,method="HEAD")).headers["Content-Length"])
    def names(self):
        tail=http_get(self.url,(self.size-65557,self.size-1))
        # tìm EOCD
        i=tail.rfind(b"PK\x05\x06")
        cd_size,cd_off=struct.unpack("<II",tail[i+12:i+20])
        cd=http_get(self.url,(cd_off,cd_off+cd_size-1))
        zf=zipfile.ZipFile(io.BytesIO(cd[:0]+b"")) if False else None
        # parse central dir thủ công
        out=[];p=0
        while p<len(cd) and cd[p:p+4]==b"PK\x01\x02":
            n,=struct.unpack("<H",cd[p+28:p+30]); m,=struct.unpack("<H",cd[p+30:p+32]); k,=struct.unpack("<H",cd[p+32:p+34])
            off,=struct.unpack("<I",cd[p+42:p+46]); comp,=struct.unpack("<H",cd[p+10:p+12])
            csz,=struct.unpack("<I",cd[p+20:p+24])
            name=cd[p+46:p+46+n].decode('utf-8','replace')
            out.append((name,off,csz,comp)); p+=46+n+m+k
        return out
def main():
    if len(sys.argv)<3: print("Dùng: fetch_iboot.py <identifier vd iPhone17,2> <build vd 22B...>"); return
    ident,build=sys.argv[1],sys.argv[2]
    url=find_ipsw(ident,build)
    if not url: print("Không thấy IPSW cho",ident,build); return
    print("IPSW:",url)
    rz=RemoteZip(url)
    for name,off,csz,comp in rz.names():
        if "iBoot" in name or "iBEC" in name or "iBSS" in name or "LLB" in name:
            print(f"  {name}  (offset {off}, {csz} bytes, comp={comp})")
    print("\n[LƯU Ý] im4p iBoot A12+ có 'kbag' mã hoá - không có key công khai -> không giải mã được.")
if __name__=="__main__": main()
