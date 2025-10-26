.global cao

.section vuk_sekcija
.word 0x33445566
.skip 8
cao:
    add %r2, %r3
    xchg %r2, %r3
    and %r2, %r3
    shl %r2, %r3
    ret
.end
