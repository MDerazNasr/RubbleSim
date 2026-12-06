"""An independent Python version of hashState (P6.1), for the known-state test.

Builds the same hand-made state as the C++ test "The hash of a known state is
fixed" and prints its hash. Run: python3 docs/study/demos/P6.1-hash-reference.py
"""
import struct
h=0xcbf29ce484222325
def byte(b):
    global h; h^=b; h=(h*0x100000001b3)&0xFFFFFFFFFFFFFFFF
def u32(v):
    for b in struct.pack('<I',v): byte(b)
def u64(v):
    for b in struct.pack('<Q',v): byte(b)
def f(v):
    for b in struct.pack('<f',v): byte(b)
def vec(*vs):
    for v in vs: f(v)
def boolean(v): byte(1 if v else 0)
def obj(id_,pos,rot,vel,ang,sleep,rest):
    u32(id_); vec(*pos); vec(*rot); vec(*vel); vec(*ang); boolean(sleep); f(rest)
u64(42); vec(0.5,-0.25); u64(2)
obj(0,(1,0.5,-2),(1,0,0,0),(0,-1.5,0.25),(0,0,0),False,0.125)
obj(1,(1,0.5,-2),(0,0,1,0),(0,-1.5,0.25),(0,0,0),True,0.125)
boolean(True); u32(1); f(0.75)
u64(1); u32(0); u32(1); f(3.5); vec(0.5,0,-0.5)
u64(1); u32(0); f(9.75); vec(0,0,0.125)
print('%016x'%h)
