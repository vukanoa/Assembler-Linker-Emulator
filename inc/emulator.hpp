#include <vector>
#include <string>
#include <unordered_map>
#include <map>
#include <cstdint>

    
using namespace std;


/*

// ------------
// --- HALT ---
// ------------
00 00 00 00 - halt

// -----------
// --- INT ---
// -----------
10 00 00 00 - int


// ------------
// --- IRET ---
// ------------
97 ab cd dd  93 ab cd dd - iret

// ------------
// --- CALL ---
// ------------
20 ab 0d dd - call 0x1EA                       | push pc; pc<=gpr[A]+gpr[B]+D 
21 ab 0d dd - call 0xAABBCCDD or call labl     | push pc; pc<=mem32[gpr[A]+gpr[B]+D]


// -----------
// --- RET ---
// -----------
93 ab cd dd - ret

// -------------
// --- JUMPS ---
// -------------
30 ab cd dd - jmp 0x1EA                        | pc <= gpr[A] + D
31 ab cd dd - beq %r1, %r2, 0x1EA              | pc <= gpr[A] + D
32 ab cd dd - bne %r1, %r2, 0x1EA              | pc <= gpr[A] + D
33 ab cd dd - bgt %r1, %r2, 0x1EA              | pc <= gpr[A] + D

38 ab cd dd - jmp 0xAABBCCDD or jmp labl                        | (pc <= mem32[grp[A] + D])
39 ab cd dd - beq %r1, %r2, 0xAABBCCDD  or  beq %r1, %r2, labl  | (pc <= mem32[grp[A] + D])
3A ab cd dd - bne %r1, %r2, 0xAABBCCDD  or  bne %r1, %r2, labl  | (pc <= mem32[grp[A] + D])
3B ab cd dd - bgt %r1, %r2, 0xAABBCCDD  or  bgt %r1, %r2, labl  | (pc <= mem32[grp[A] + D])

                      
// ------------
// --- XCHG ---
// ------------
40 0b c0 00 - xchg %r1, %r2   |   temp<=gpr[B]; gpr[B]<=gpr[C]; gpr[C]<=temp;


// ------------------
// --- ARITHMETIC ---
// ------------------
50 ab c0 00 - add %r1, %r2    |   gpr[A]<=gpr[B] + gpr[C] 
51 ab c0 00 - sub %r1, %r2    |   gpr[A]<=gpr[B] - gpr[C] 
52 ab c0 00 - mul %r1, %r2    |   gpr[A]<=gpr[B] * gpr[C] 
53 ab c0 00 - div %r1, %r2    |   gpr[A]<=gpr[B] / gpr[C] 

// -------------
// --- LOGIC ---
// -------------
60 ab c0 00 - not %r1         |   grp[A] <= ~grp[B]
61 ab c0 00 - and %r1, %r2    |   gpr[A]<=gpr[B] & gpr[C] 
62 ab c0 00 - or  %r1, %r2    |   gpr[A]<=gpr[B] | gpr[C] 
63 ab c0 00 - xor %r1, %r2    |   gpr[A]<=gpr[B] ^ gpr[C]


// -------------
// --- SHIFT ---
// -------------
70 ab c0 00 - shl %r1, %r2    |   gpr[A]<=gpr[B] << gpr[C] 
71 ab c0 00 - shr %r1, %r2    |   gpr[A]<=gpr[B] >> gpr[C] 


// -------------
// --- STORE ---
// -------------
80 ab cd dd - st %r1, 0x1EA or
              st %r1, [%r2] or
              st %r1, [%r2 + 0x1EA]   |  mem32[gpr[A]+gpr[B]+D]<=gpr[C] 

81 ab cd dd - push %r1                |  gpr[A]<=gpr[A]+D; mem32[gpr[A]]<=gpr[C] 

82 ab cd dd - st %r1, 0xAABBCCDD or
              st %r1, labl            |  mem32[mem32[gpr[A]+gpr[B]+D]]<=gpr[C] 




// ------------
// --- LOAD ---
// ------------
91 ab cd dd - ld $0x1EA, %r1,
              ld %r1, %r2               |  gpr[A]<=gpr[B]+D 


92 ab cd dd - ld $0xAABBCCDD, %r1    or
              ld $labl, %r1          or
              ld 0x1EA, %r1          or
(addi. instr) ld 0xAABBCCDD, %r1     or (after, we'll also have: 92 11 00 00)
(addi. instr) ld labl, %r1           or (after, we'll also have: 92 11 00 00)
              ld [%r1], %r2          or
              ld [%r1 + 0x1EA], %r2     |  gpr[A]<=mem32[gpr[B]+gpr[C]+D]   
                                       


*/

enum Instruction_Types{
   INSTR_HALT = 0,
   INSTR_INT,
   INSTR_CALL,
   INSTR_JUMP,
   INSTR_XCHG,
   INSTR_ARIT,
   INSTR_LOGIC,
   INSTR_SHIFT,
   INSTR_STORE,
   INSTR_LOAD
};

enum Call_Modes{
    CALL_12LIT = 0,         // 20 ab cd dd    | call 0x1EA
    CALL_FROM_MEMORY        // 21 ab cd dd    | call 0xAABBCCDD  or call labl
};

                             // This column
                             //  |
enum Jump_Modes{             //  v
    JMP_12LIT = 0,           // 30 ab cd dd   | jmp 0x1EA
    BEQ_12LIT,               // 31 ab cd dd   | beq 0x1EA
    BNE_12LIT,               // 32 ab cd dd   | bne 0x1EA
    BGT_12LIT,               // 33 ab cd dd   | bgt 0x1EA
    JMP_FROM_MEMORY = 8,     // 38 ab cd dd   | jmp 0xAABBCCDD or jmp labl
    BEQ_FROM_MEMORY,         // 39 ab cd dd   | beq 0xAABBCCDD or beq labl
    BNE_FROM_MEMORY,         // 3A ab cd dd   | bne 0xAABBCCDD or bne labl
    BGT_FROM_MEMORY          // 3B ab cd dd   | bgt 0xAABBCCDD or bgt labl
};

                             // This column
                             //  |
enum Arithmetic_Instructions{//  v
    ADD = 0,                 // 50 ab cd dd   | add %r1, %r2
    SUB,                     // 51 ab cd dd   | sub %r1, %r2
    MUL,                     // 52 ab cd dd   | mul %r1, %r2
    DIV                      // 53 ab cd dd   | div %r1, %r2
};


                             // This column
                             //  |
enum Logical_Instructions{   //  v
    NOT = 0,                 // 60 ab cd dd   | not %r1
    AND,                     // 61 ab cd dd   | and %r1, %r2
    OR,                      // 62 ab cd dd   | or  %r1, %r2
    XOR                      // 63 ab cd dd   | xor %r1, %r2
};                           
                            

                             // This column
                             //  |
enum Shift_Instructions{     //  v
    SHL = 0,                 // 70 ab cd dd   | shl %r1, %r2
    SHR                      // 71 ab cd dd   | shr %r1, %r2
};                           
                            

enum Store_Modes{
    STORE_MEM_LIT__OR__MEM_REG__OR__MEM_REG_PLUS_LIT,
    STORE_PUSH,
    STORE_MEM_MEM_LIT__OR__MEM_MEM_SYM
};

enum Load_Modes{
    LOAD_CSRRD, 
    LOAD_LIT__OR__REG,
    LOAD_MEM_OFFST_TO_LIT__OR__MEM_LIT__OR__MEM_MEM_OFFST_TO_LIT__OR__MEM_REG__OR__MEM_REG_PLUS_LIT,
    LOAD_POP_GPR,
    LOAD_CSRWR = 4,
    LOAD_POP_CSR = 7  // Second "part" of "iret" instruction  | pop pc; pop status;
                      //  |                                             ~~~~~~~~~~~
                      //  |                                                ^
                      //  |                                                |
                      //  --------------------------------------------------
};

class Emulator {
public:
    static Emulator& getInstance() // Signleton Design-Pattern
    {
        static Emulator instance;
        return instance;
    }

private:
    Emulator() {}; // Private Constructor

    /* Constants */
    const uint8_t ONE_INSTRUCTION_SIZE_IN_BYTES = 4;

    const uint8_t INVALID_INSTRUCTION = 1;
    const uint8_t TIMER_INTERRUPT     = 2; // Unsupported in this program
    const uint8_t TERMINAL_INTERRUPT  = 3; // Unsupported in this program
    const uint8_t SOFTWARE_INTERRUPT  = 4;

    map<uint32_t, uint8_t> memory;

    uint32_t gpr[16];
    uint32_t csr[3];

    /* References */
    uint32_t& sp = gpr[14];
    uint32_t& pc = gpr[15];

    uint32_t& status = csr[0];
    uint32_t& handle = csr[1];
    uint32_t& cause  = csr[2];

public:
    ~Emulator();
    Emulator(Emulator const &) = delete;       // Don't implement
    void operator=(Emulator const &) = delete; // Don't implement




    /* Helpers */
    vector<uint8_t> parse_bytes                (const string& rest_of_line);
    void            mask_external_interrupts   ();
    void            unmask_external_interrupts (); // Enable
    void            unsupported_instruction    (vector<uint8_t>& one_instruction_bytes);
    void            util_push                  (uint32_t value);
    uint32_t        util_pop                   ();

    /* Printers */
    void print_program_state();
    void print_memory_state ();

    /* Start it up */
    void reset_emulator();
    void run_program();

    /* Emulating */
    bool execute_one_instruction();
    void assign_value_to_non_gpr_zero_reg(uint8_t index, uint32_t value);

    /* Work with Memory */
    void     populate_memory (string input_hex_file_name);
    uint32_t fetch_4bytes    (uint32_t address);
    void     embed_4bytes    (uint32_t address, uint32_t value);

    /* Types of instructions */
    void instr_int        ();
    void instr_call       (vector<uint8_t>& one_instruction_bytes);
    void instr_jump       (vector<uint8_t>& one_instruction_bytes);
    void instr_xchg       (vector<uint8_t>& one_instruction_bytes);
    void instr_arithmetic (vector<uint8_t>& one_instruction_bytes);
    void instr_logical    (vector<uint8_t>& one_instruction_bytes);
    void instr_shift      (vector<uint8_t>& one_instruction_bytes);
    void instr_store      (vector<uint8_t>& one_instruction_bytes);
    void instr_load       (vector<uint8_t>& one_instruction_bytes);
};
