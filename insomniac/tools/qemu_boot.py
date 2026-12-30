#!/usr/bin/env python3
"""qemu_boot.py <Image> <System.map> <out folder> [initrd.lz4]
needs qemu-system-aarch64 and qemu_s8.dtb: dtc -I dts -O dtb qemu_s8.dts -o qemu_s8.dtb
boots a kernel in qemu virt. An init function that
crashes or hangs because the Exynos hardware is missing gets replaced by "return 0" and the kernel starts again."""
import struct,sys,subprocess,time,socket,os,re,json
img,smap,out=sys.argv[1:4]; initrd=sys.argv[4] if len(sys.argv)>4 else None
os.makedirs(out,exist_ok=True)
S={}; 
for l in open(smap):
    a,t,n=l.split()[:3]; S.setdefault(n,int(a,16))
T=S['_text']; D=bytearray(open(img,'rb').read())
# tables of init functions: rela entries whose place lies between __initcall_start and __initcall_end
names={}
for l in open(smap):
    a,t,n=l.split()[:3]
    if t in 'tT': names.setdefault(int(a,16),n)
s0=S.get('__initcall_start') or S['__initcall0_start'] if '__initcall0_start' in S else S['__initcall_start']; s1=S['__initcall_end']
s0=S['__initcall_start']
rela={}
lo,hi=struct.pack('<Q',s0),struct.pack('<Q',s1)
for off in range(0,len(D)-24,8):
    pl=int.from_bytes(D[off:off+8],'little')
    if s0<=pl<s1 and int.from_bytes(D[off+8:off+16],'little')==0x403: rela[int.from_bytes(D[off+16:off+24],'little')]=off
print('init functions',len(rela))
ret0=None
i=D.find(struct.pack('<II',0x52800000,0xd65f03c0))  # mov w0,#0 ; ret
while i>=0 and not (i%4==0 and i<S['_etext']-T): i=D.find(struct.pack('<II',0x52800000,0xd65f03c0),i+1)
ret0=T+i
for fn in os.environ.get('NOFN','pmucal_rae_handle_seq exynos_ss_save_context exynos_smc').split(): D[S[fn]-T:S[fn]-T+8]=struct.pack('<II',0x52800000,0xd65f03c0)
skipf=out+'/skip.json'; skip=json.load(open(skipf)) if os.path.exists(skipf) else []
def boot(sec):
    B=bytearray(D)
    byname={names.get(a):o for a,o in rela.items()}
    for n in [x for x in skip if x in byname]: B[byname[n]+16:byname[n]+24]=struct.pack('<Q',ret0)
    f=out+'/Image'; open(f,'wb').write(B); mon=out+'/mon'
    if os.path.exists(mon): os.remove(mon)
    cmd=['qemu-system-aarch64','-M','virt,gic-version=3,dtb-randomness=off','-cpu','cortex-a57','-smp','20','-dtb',os.path.join(os.path.dirname(os.path.abspath(__file__)),'qemu_s8.dtb'),'-m','1024','-display','none','-action','reboot=shutdown,shutdown=pause','-serial','null','-monitor',f'unix:{mon},server,nowait','-kernel',f,'-append','ignore_loglevel initcall_debug log_buf_len=16M panic=0 '+os.environ.get('XARGS','')]
    if initrd: cmd+=['-initrd',initrd]
    p=subprocess.Popen(cmd); s=None
    for _ in range(50):
        try: s=socket.socket(socket.AF_UNIX); s.connect(mon); break
        except OSError: time.sleep(.05)
    s.settimeout(20)
    def c(x):
        s.sendall((x+'\n').encode()); b=b''
        while not b.rstrip().endswith(b'(qemu)') or len(b)<len(x)+12: b+=s.recv(65536)
        return b.decode(errors='replace')
    b=b''
    while not b.rstrip().endswith(b'(qemu)'): b+=s.recv(4096)
    last=None; same=0; t0=time.time()
    while time.time()-t0<sec:
        time.sleep(.3)
        st=c('info status')
        if 'paused' in st: break
    c('stop'); log=grab(c)
    if not log: log=[]; print('NO LOG', [hex(int.from_bytes(rd(c,S['log_buf'],8),'little'))])
    s.sendall(b'quit\n')
    try: p.wait(3)
    except Exception: p.kill(); p.wait()
    return log
def pa(v): return v-0xffffffc000000000+0x40000000 if v<0xffffffff00000000 and v>=0xffffffc000000000 else v-T+0x40080000
def rd(c,v,n):
    f=out+'/m'; c(f'pmemsave {pa(v):#x} {n:#x} "{f}"'); 
    try: return open(f,'rb').read()
    except OSError: return b''
def grab(c):
    x=rd(c,S['log_buf'],8)
    if len(x)<8: return []
    v=int.from_bytes(x,'little')
    if v<0xffffff8000000000: v=S['__log_buf']
    n=0x1000000 if v>=0xffffffc000000000 else 0x20000
    d=rd(c,v,n); i=d.find(b'Linux version'); r=[]
    if i<0: return []
    for h in range(16,64,4):
        if i<h: continue
        ts,ln,tl,dl=struct.unpack('<QHHH',d[i-h:i-h+14])
        if ts==0 and h+tl<=ln<h+tl+dl+8 and tl>50: break
    else: return []
    p=i-h
    while p+h<len(d):
        ts,ln,tl,dl=struct.unpack('<QHHH',d[p:p+14])
        if ln==0 or tl>ln: break
        r.append('[%9.6f] %s'%(ts/1e9,d[p+h:p+h+tl].decode(errors='replace'))); p+=ln
    return r
end=time.time()+float(os.environ.get('MAXT','90'))
while time.time()<end:
    log=boot(float(os.environ.get('SEC','20')))
    if not log: continue
    open(out+'/log','w').write('\n'.join(log))
    open_=None
    for l in log:
        m=re.search(r'calling  (\S+?)\+0x0/',l)
        if m: open_=m.group(1)
        m=re.search(r'initcall (\S+?)\+0x0/\S+ returned',l)
        if m and m.group(1)==open_: open_=None
    if open_ is None: print('no open init function, last lines:',*log[-3:],sep='\n  '); break
    if open_ in skip: print('already skipped?',open_); break
    skip.append(open_); json.dump(skip,open(skipf,'w')); 
print('skipped',len(skip),skip)
