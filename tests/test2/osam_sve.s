# .global huhi,    muhi,   buhi,ciki  # Would be error because they aren't def
# .extern woo, moo, loooo,to, obbb
.extern card
.extern ime, simb
.global food

.section prva_sek
call rosa            # 21 F0 00 04  # It should be 0x004 it's offst frm sm_pol
add %r2, %r1         # 50 12 10 00
call cap             # 21 F0 00 08  TODO: check
call card            # 21 F0 00 08  TODO: check


.section blabla
rosa:
ld $3, %r3            # 91 30 00 03  GOOD
ld $0x55667788, %r9   # 92 9F 00 48  GOOD                   # 0x48 = 72
food:
ld $simb, %r4         # 92 4F 00 00  GOOD

ld 5, %r5             # 92 50 00 05  GOOD
ld 0x11223344, %r5    # 92 5F 00 38  reg5 = [pc + offset]   # 0x38 = 56
                      # 92 55 00 00  reg5 = [reg5]

ld ime, %r6           # 92 6F 00 38  reg6 = [pc + offset]   # 0x38 = 56
                      # 92 66 00 00  reg6 = [reg6]        

ld %r4, %r6           # 91 64 00 00  GOOD

ld [%r7], %r8         # 92 87 00 00  GOOD
ld [%r7 + 2], %r8     # 92 87 00 02  GGOD

call 0x7BC            # 20 00 07 BC  GOOD
call 0xEEFFCCDD       # 21 F0 00 10  GOOD   # 0x10 = 16 offset to 0xEEFFCCDD
call rosa             # 21 F0 0F C8  GOOD   # 0xfc8 is -56 repr. in 2's complem

jmp  0x5EF            # 30 00 05 EF  GOOD
jmp  0xFC000004       # 38 F0 00 08  GOOD   # 0x08 is 8 offset to 0xFC000004
jmp  rosa             # 38 F0 0F BC  GOOD   # 0xFBC is -68 repr. in 2's complem


.section neka_sekcija
ld [%r5], %r9         # 92 95 00 00 GOOD
.word 11, 12, 13
.word cap
cap:
csrwr %r8, %status    # 94 08 00 00 GOOD     # csr<0> is "status"
csrrd %status, %r8    # 90 80 00 00 GOOD     # csr<0> is "status"

.section third_section
.word 0xAABBCCDD
.word 0x11223344

.section druga_sek
.word 0x33445566
.word 0x11FF22EE



.end

