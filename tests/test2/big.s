.extern cao
#.extern vegeta, goku

.section tanjir_sek
    ld $0x2, %r2
    ld $0x3, %r3
gore:
    xchg %r2, %r3
    call brain
    ld $0xCD, %r9
    jmp finish

brain:
    call cao
    call light
    ret

nole:
    ld $1, %r0
    ld $2, %r0
    ld $3, %r0
    ld $4, %r0
    xor %r2, %r0
    add %r2, %r0
    div %r8, %r1
    ret
#    div %r1, %r8   # Div with 0
finish:
#    jmp goku
#    jmp vegeta
    ld $68, %r13
    halt

.section not_use_sek
    not %r8
    not %r8
    not %r8
    

.section nova_sek
light:
    ld %r3, %r8
    ld $2, %r10
    ld $1, %r12

    call nole
    # jmp nole

    sub %r12, %r10
    shr %r10, %r8
    add %r2, %r8
    not %r8
    ret

.end
