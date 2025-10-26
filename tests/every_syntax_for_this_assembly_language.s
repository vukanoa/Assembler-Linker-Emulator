# This is EVERYTHING you can write in this assembly language
# You can only combine these things
# You can, of course, change literal values and symbol names, but that goes
# without saying



# ==================
# === DIRECTIVES ===
# ==================

.global a
.global a, b, c

.extern a
.extern a, b, c

.section name_of_my_section

.word 7
.word 7, 8, 3, 2
.word symb0
.word symb1, symb2, symb3
.word 7, symb0, 3, symb4, 8, symb5, 9, 10
.word symb0, 3, symb4, 8, symb5, 9, 10, sym3dd

.skip 13
.skip 0x487

.end


# ==============
# === LABELS ===
# ==============

#Labels
some_label:

another_label: # with a comment on the same line


# ====================
# === INSTRUCTIONS ===
# ====================


    halt
    int  # Comment next to an instruction
  iret


# Calls
  call 0xAABB
  call myfunc

    ret

jmp 0xAABBCCDD
jmp simbol

# BEQs
beq    %r4,   %r8,  mylabel
beq    %r4,   %r8,  0xFFEEDDCC

# BNEs
bne    %r4,   %r8,  mylabel
bne    %r4,   %r8,  0xFFEEDDCC

# BGTs
bgt    %r4,   %r8,  mylabel
bgt    %r4,   %r8,  0xFFEEDDCC

# push & pop
push %r5
pop  %r10

# Exchange
xchg %r3, %r11

# Arithmetics
add %r3, %r11
sub %r3, %r11
mul %r3, %r11
div %r3, %r11

# Logics
not %r2
and %r3, %r11
or  %r3, %r11
xor %r3, %r11

# Shifts
shl %r3, %r11
shr %r3, %r11

# LD with all possible "operand" types
ld $100, %r8
ld $sim, %r8
ld 0xCCDD, %r5
ld simb, %r12
ld %r2, %r9
ld [%r1], %r10
ld [%r1 + 73], %r4   # Here 73 MUST fit in 12 bits

# ST with all possible "operand" types
st %r6, 0xAABBCCDD
st %r6, sembol
st %r6, [%r7]
st %r6, [%r7 + 0x254] # Here 0x254 MUST fit in 12 bits
