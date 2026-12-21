import sys,ctypes as c,struct
sys.path.insert(0,'deps')
from unicorn import *
from unicorn.arm_const import *
lib=c.CDLL('./mock.dylib');fault="fault" in sys.argv; lib.initTest(int(fault))
out=(c.c_int*16)()
a=open('Nano-R4-code-flash.bin','rb').read()
u=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
ram=0x20000000
u.mem_map(0,0x40000);u.mem_write(0,a)
u.mem_map(ram,0x8000);u.mem_write(ram,a[0x13e74:0x13e74+0x14c])
pins=[0]*32;pos=0;now=0;raw=60
def callback(u,p,size,user):
 global pos
 x=u.reg_read(UC_ARM_REG_R0); y=u.reg_read(UC_ARM_REG_R1)
 if p==0x5478:
  assert (y,u.reg_read(UC_ARM_REG_R2),u.reg_read(UC_ARM_REG_R3))==(9,500,2500)
  r=int(not fault)
 elif p==0xec08:r=pins[x]
 elif p==0xe528:r=raw
 elif p==0xeda8:r=now
 elif p==0xebf0:pins[x]=y;r=0
 elif p==0x55d8:pos=y;r=0
 else:r=0
 u.reg_write(UC_ARM_REG_R0,r)
 u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
for p in [0xebc0,0xe6cc,0x1158e,0x5e44,0x6056,0x78ac,0x5478,0x53ae,0x53b8,0xec08,0xe528,0xeda8,0xebf0,0x55d8,0x4418,0x115b0,0xe9dc,0xe9e4,0xeabc,0xead4,0xea00,0xeac0,0xea14]:
 u.hook_add(UC_HOOK_CODE,callback,begin=p,end=p)
def val(b,k):return struct.unpack_from('<i',b,k)[0]
ticks=0; seen=set(); results=set()
def run(n,keys=0,stock=1,beam=60,dt=5):
 global now,raw,ticks,stage
 for _ in range(n):
  ticks+=1;now=(now+dt)&0xffffffff;raw=beam
  pins[7]=int(not(keys&1));pins[8]=int(not(keys&2));pins[14]=stock
  u.reg_write(UC_ARM_REG_SP,ram+0x7f00);u.reg_write(UC_ARM_REG_LR,0x30001)
  u.emu_start(0x4e7d,0x30000,count=3000)
  assert u.reg_read(UC_ARM_REG_PC)==0x30000
  b=u.mem_read(ram,0x1e4)
  stage=b[0x1d6];seen.add(stage);results.add(b[0x1c7])
  expected=[stage,b[0x1c7],pos,*pins[10:13],b[0x14c],b[0x14d],b[0x1b5],val(b,20),val(b,12),val(b,0x1bc),b[0x1dc],b[0x1b2],b[0x1c6],b[0x1b3]]
  lib.tick(now,keys,stock,beam,out)
  assert expected==list(out),(ticks,now,keys,stock,beam,expected,list(out))
u.reg_write(UC_ARM_REG_SP,ram+0x7f00);u.reg_write(UC_ARM_REG_LR,0x30001)
u.emu_start(0x5179,0x30000,count=3000)
assert u.reg_read(UC_ARM_REG_PC)==0x30000 and pins[16]==1
if fault:
 run(20);run(500,3);run(100)
 assert stage==11 and out[1]==8 and not any(out[3:6])
 print("Servo failure matched",ticks,"ticks");sys.exit()
run(20,3);run(10,1);run(10);run(1500,3);assert out[1]==1 and stage==0
run(100,3);run(50)
for goal in range(2,11):
 for key in [1,2,0]:
  run(12)
  for i in range(1700):
   run(1,3)
   if stage==goal:break
  assert stage==goal
  run(400,key);run(20);assert out[1]==2
for stock,v in [(0,40),(1,100),(1,1023),(1,23),(1,24),(1,99),(1,0)]:
 run(60);run(80,3,stock,v);run(500)
run(140,beam=150)
for target in [3,4]:
 for v in [0,100,60]:
  run(140,beam=150)
  for i in range(120):
   run(1,3)
   if stage==target:break
  assert stage==target
  run(15,3,int(v!=60),v);run(80)
run(120,beam=10);run(120,beam=60)
run(60,beam=2);run(60,3,beam=50);assert out[1]==6
run(60,beam=50);run(10,1);run(130,beam=50)
assert not out[6] and not out[7]
run(40,beam=0);run(60,beam=100)
assert not out[6] and out[7]
run(1,dt=0xffffffff-now-2500);run(1550,3);run(100)
assert out[1]==1 and seen==set(range(11)) and results=={0,1,2,3,4,6,7}
print('Matched ticks',ticks,'states',sorted(seen),'results',sorted(results))
