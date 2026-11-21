import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
from check_candidate_elf import (
    Section,LoadSegment,verify,verify_flash_loads,read_load_segments,
    SIGNATURE,SIGNATURE_ADDR)
import struct

def s(name,addr,size,flags=2,kind=1,offset=0):
    return Section(name,addr,size,flags,kind,offset)

def vectors(sp=0x2000C000,reset=0x08006041,extra=0x08006041):
    words=[sp,reset,extra]+[0]*13   # 16 core exception slots
    return struct.pack("<16I",*words)

def image(vec=None):
    return (vec or vectors())+b"_"*16+SIGNATURE+b"!"*16

raw=image()
good=[s(".isr_vector",0x08006000,64,offset=0),
      s(".text",0x08006040,16,flags=6,offset=64),
      s(".mySegment",SIGNATURE_ADDR,16,offset=80),
      s(".data",0x20000000,8),s(".bss",0x20000008,32,kind=8)]
assert verify(good,raw)==(SIGNATURE_ADDR+16,0x20000028)
bad=[
    [good[0],s(".text",0x08005fff,17,flags=6,offset=64),*good[2:]],
    [good[0],s(".text",0x08033ff0,32,flags=6,offset=64),*good[2:]],
    [*good[:3],s(".data",0x20000ff0,48),good[4]],
    [*good[:2],s(".mySegment",SIGNATURE_ADDR+4,16,offset=80),*good[3:]],
    [*good[:2],s(".extra",0x08006048,8,offset=64),*good[2:]],
    # Static RAM may not reach the inherited DMA button buffer at 0x20000C00.
    [*good[:4],s(".bss",0x20000008,0xBF9,kind=8)],
    # The vector table must exist, once, at the start of application flash.
    [g for g in good if g.name!=".isr_vector"],
    [s(".isr_vector",0x08033000,64,offset=0),*good[1:]],
    [s(".isr_vector",0x08006000,64,kind=8),*good[1:]],
    [s(".isr_vector",0x08006000,60,offset=0),*good[1:]],
]
for sections in bad:
    try: verify(sections,raw)
    except ValueError: continue
    raise AssertionError("accepted invalid flash/RAM/vector layout")
assert verify([*good[:4],s(".bss",0x20000008,0xBF8,kind=8)],raw)==(
    SIGNATURE_ADDR+16,0x20000C00)
# Bad stack pointer or handlers: the bootloader would start nothing usable.
for vec in (vectors(sp=0),vectors(sp=0x2000C008),vectors(sp=0x2000BFFC),
            vectors(sp=0x10000000),vectors(reset=0x08006040),
            vectors(reset=0),vectors(reset=0x08000101),
            vectors(reset=SIGNATURE_ADDR|1),vectors(extra=0x20000001),
            vectors(extra=0x08006051)):
    try: verify(good,image(vec))
    except ValueError: continue
    raise AssertionError("accepted an unusable vector table")
assert verify(good,image(vectors(extra=0)))==(SIGNATURE_ADDR+16,0x20000028)
# The update-mode buffer is allowed only as exactly 2 KiB NOLOAD at 0x2000A000.
upd=s(".mpk225_update",0x2000A000,0x800,flags=3,kind=8)
assert verify([*good,upd],raw)==(SIGNATURE_ADDR+16,0x20000028)
for wrong in (s(".mpk225_update",0x2000A800,0x800,flags=3,kind=8),
              s(".mpk225_update",0x2000A000,0x801,flags=3,kind=8),
              s(".mpk225_update",0x2000A000,0x800,flags=3,kind=1),
              s(".other_fixed",0x2000A000,0x800,flags=3,kind=8)):
    try: verify([*good,wrong],raw)
    except ValueError: continue
    raise AssertionError("accepted a misplaced fixed RAM section")
try: verify(good,raw[:20])
except ValueError: pass
else: raise AssertionError("accepted missing signature")

# Initialized RAM has a flash *load* address that section VMA alone misses.
segments=[
    LoadSegment(0x08006000,0x08006000,80,80,0),
    LoadSegment(SIGNATURE_ADDR,SIGNATURE_ADDR,16,16,80),
    LoadSegment(0x20000000,0x08009000,8,8,0),
]
assert verify_flash_loads(good,segments)==SIGNATURE_ADDR+16
unsafe=[
    [*segments[:2],LoadSegment(0x20000000,0x08033FFC,8,8,0)],
    [*segments[:2],LoadSegment(0x20000000,SIGNATURE_ADDR+8,8,8,0)],
    [*segments[:2],LoadSegment(0x20000000,0x08005000,8,8,0)],
    segments[:2],  # missing .data PT_LOAD
]
for item in unsafe:
    try: verify_flash_loads(good,item)
    except ValueError: continue
    raise AssertionError("unsafe initialized-RAM flash load accepted")

fake=bytearray(128)
fake[:6]=b"\x7fELF\x01\x01"
struct.pack_into("<I",fake,28,52)  # ELF program-header offset
struct.pack_into("<HH",fake,42,32,1)  # 1 ELF32 program header
struct.pack_into("<IIIIIIII",fake,52,1,96,0x20000000,
                 0x08009000,8,8,6,4)
parsed=read_load_segments(bytes(fake))
assert len(parsed)==1 and parsed[0].paddr==0x08009000
try: read_load_segments(bytes(fake[:80]))
except ValueError: pass
else: raise AssertionError("truncated initialized-data segment was accepted")
print("PASS: ELF section/VMA, program-header LMA, fixed RAM, load collisions, signature rejection, vector table, 0x20000C00 static-RAM limit")
