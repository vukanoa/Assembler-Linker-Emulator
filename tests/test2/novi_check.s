.extern food
.global card, simb, ime
# .global something            # would be error, because it's NOT defined here

.section prva_sek
       jmp donut               # 38 f0 00 0c    # 0x0c = 12   Good small_back
       jmp 0x8899AABB          # 38 f0 00 30    # 0x30 = 48
       jmp donut               # 38 f0 00 04    # 0x04 = 4    Good small_back
       add %r1, %r2            # 50 21 20 00
donut:                 # small_backpatching works!
       add %r1, %r2            # 50 21 20 00
.word 0xAABBCCDD               # dd cc bb aa
       jmp card                # 38 f0 00 28    # It should be 0x28 = 40
.skip 8                        # 00 00 00 00
                               # 00 00 00 00
card:
.word 0x11223344               # 44 33 22 11
       jmp food                # 38 f0 0? ??    # It should be 0x14 = 20
       jmp key                 # 38 f0 0? ??    # 0x0C = 12, offst frm symb_pol
simb:
       jmp donut       # WOOOOORKS!!! negative offset in 12bits: 0xFDC == -36
       jmp key                 # 38 f0 0? ??    # It should be 0x04 = 4

.section druga_sek
.word 0xFFFFEEEE               # EE EE FF FF
.word 0xAAAABBBB               # BB BB AA AA
.word 0x11112222               # 22 22 11 11
ime:
.word 0x33334444               # 44 44 33 33
.word 0x55555566               # 66 55 55 55
key:
.end
