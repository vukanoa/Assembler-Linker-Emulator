#include <iostream>
#include <cstring>
#include <fstream>
#include <sstream>
#include <iomanip>


// Personal
#include "../inc/emulator.hpp"


using namespace std;

int main(int argc, char *argv[])
{
    if (argc != 2)
    {
        cout << "\n\t======================="
             << "\n\t=== Emulator ERROR: ==="
             << "\n\t======================="
             << "\n\t\t"
             << "You MUST provide exactly ONE argument!"
             << "\n\t\t(name of the input hex file)"
             << "\n\n";

        return -1;
    }

    string input_hex_file_name = argv[1];

    Emulator::getInstance().populate_memory(input_hex_file_name);
    Emulator::getInstance().run_program();

    /* --printing-- */
    // Emulator::getInstance().print_memory_state();

    return 0;
}

Emulator::~Emulator()
{

}




/* ========================================================================= */
/* =============================   HELPERS   =============================== */
/* ========================================================================= */

std::vector<uint8_t>
Emulator::parse_bytes(const std::string& str_bytes_part)
{
    std::vector<uint8_t> vec_bytes;

    /* Parse it using std::istringstream. It ignores ' ', '\t', '\n' */
    std::istringstream input_str_stream(str_bytes_part);
    std::string str_byte;

    while (input_str_stream >> str_byte)
    {
        /* Explicit cast from string to "unsigned long"  */
        /* Implicit cast from "unsigned long" to uint8_t */
        //                          string    end    base
        uint8_t byte = std::stoul(str_byte, nullptr, 16);

        vec_bytes.push_back(static_cast<uint8_t>(byte));
    }

    return vec_bytes;
}


void Emulator::mask_external_interrupts () // Disable
{
    status = status | 0x04; // Set 1 to 3rd LSB bit
}

void Emulator::unmask_external_interrupts () // Enable
{
    status = status & (~0x04); // AND with 0xFFFFFFFB = 1111 ... 1011
}


void Emulator::util_push(uint32_t value)
{
    for (int i = 3; i >= 0; i--)
    {
        uint8_t byte = (value >> (i * 8)) & 0xFF;

        /*
            Two important things regarding the "Stack pointer", i.e. "SP":

                1. Stack "grows" toward lower addresses.

                2. Stack pointer contains the address of the OCCUPIED location
                   at the top of the stack.
        */
        sp--; // Because "sp" points to the addres of the OCCUPIED location
        memory[sp] = byte;
    }
}

uint32_t Emulator::util_pop()
{
    uint8_t value = 0;

    for (int i = 0; i < 4; i++)
    {
        uint8_t byte = memory[sp];
        value |= (static_cast<uint32_t>(byte) << (i * 8));

        /*
            Two important things regarding the "Stack pointer", i.e. "SP":

                1. Stack "grows" toward lower addresses.

                2. Stack pointer contains the address of the OCCUPIED location
                   at the top of the stack.

            Since it "grows" toward LOWER addresses, we want to "shrink" it.
            Therefore, we must INCREMENT our "sp".
        */
        sp++; // Since it "grows" toward LOWER addresses, we want to "shrink"
    }

    return value;
}


void Emulator::unsupported_instruction(vector<uint8_t>& one_instruction_bytes)
{
    cout << "\n\t======================="
         << "\n\t=== Emulator ERROR: ==="
         << "\n\t======================="
         << "\n\t\t"
         << "Unsupported instruction: ";

    for (int i = 0; i < ONE_INSTRUCTION_SIZE_IN_BYTES; i++)
    {
        uint8_t byte = one_instruction_bytes[i];
        cout << setfill('0') << setw(2) << hex << static_cast<int>(byte) << dec << " ";
    }

    cout << "\n\n";
    exit(-1);

    // util_push(status);
    // util_push(pc);

    // cause = INVALID_INSTRUCTION; // "cause" represents the reason for interrupt
    // mask_external_interrupts(); // DISABLE future interrupts

    // pc = handle; // "handle" holds the address of the interrupt_routine
}




/* ========================================================================= */
/* =============================   PRINTERS   ============================== */
/* ========================================================================= */

void Emulator::print_program_state()
{
    cout << "\n\t-----------------------------------------------------------------";
    cout << "\n\tEmulated processor executed halt instruction";
    cout << "\n\tEmulated processor state:";

    for (int i = 0; i < 16; i++)
    {
        if (i % 4 == 0)
            cout << "\n\t";
        if (i < 10)
            cout << " ";

        // cout << "r" << i << "=0x00000000" << "   ";

        cout << "r"
             << std::dec
             << i
             << "=0x"
             << std::setfill('0')
             << std::setw(8)
             << std::hex
             << gpr[i];

        if ((i+1) % 4 != 0)
             cout << "   ";
    }

    cout << "\n\n";
}


void Emulator::print_memory_state()
{
    cout << "\n"
         << "\n\t================================="
         << "\n\t========= Memory state: ========="
         << "\n\t================================="
         << "\n";

    uint32_t previous_address = 0;

    int i = 0;
    for (const auto& pair : memory)
    {
        const uint32_t address = pair.first;
        const uint8_t  byte    = pair.second;

        // if (i++ >= 0) // One-below-the-other
        if (i == 0 || previous_address+1 != address)
        {
            cout << "\n\t"
                 << std::setfill('0')
                 << std::setw(8)
                 << std::hex
                 << std::uppercase
                 << address
                 << ": "
                 << std::dec;

            i = 0;
        }
        i++;

        cout << std::setfill('0')
             << std::setw(2)
             << std::hex
             << std::nouppercase
             << static_cast<int>(byte)
             << " "
             << std::dec;

        if (i == 8)
            i = 0;

        previous_address = address;
    }

    cout << "\n\n";
}



/* ========================================================================= */
/* ==========================   START IT UP   ============================== */
/* ========================================================================= */

void Emulator::reset_emulator()
{
    // sizeof(gpr) = 64;  It's 16 * sizeof(uint32_t) --> 16 * 4 = 64
    // sizeof(csr) = 12;  It's  3 * sizeof(uint32_t) -->  3 * 4 = 12

    memset(gpr, 0, sizeof(gpr));
    memset(csr, 0, sizeof(csr));

    pc = 0x40000000; // TODO: What if we specify some other address?
}

void Emulator::run_program()
{
    reset_emulator();

    bool halt_executed = false;
    while ( ! halt_executed)
    {
        halt_executed = execute_one_instruction();
    }

    /* Once the program executed "halt" */
    print_program_state();
}



/* ========================================================================= */
/* =============================   EMULATING   ============================= */
/* ========================================================================= */

bool Emulator::execute_one_instruction()
{
    vector<uint8_t> one_instruction_bytes(ONE_INSTRUCTION_SIZE_IN_BYTES, 0);

    /* --printing-- */
    // cout << "\n\t\t\t\t";
    for (int i = 0; i < ONE_INSTRUCTION_SIZE_IN_BYTES; i++)
    {
        /* --printing-- */
        // cout << setfill('0') << setw(2) << hex << static_cast<int>(memory[pc]) << dec << " ";
        one_instruction_bytes[i] = memory[pc++];
    }

    
    uint8_t op_code = (one_instruction_bytes[0] >> 4) & 0x0F;
    uint8_t MMMM    = (one_instruction_bytes[0] >> 0) & 0x0F;

    switch (op_code)
    {
        case INSTR_HALT:
            if (MMMM == 0) // "halt"
            {
                return true; // Executed "halt"
            }
            else if (MMMM == 1) // "int)
            {
                instr_int();
                return false;
            }
            break;

        case INSTR_INT:
            instr_int();
            return false;

        case INSTR_CALL:
            instr_call(one_instruction_bytes);
            return false;

        case INSTR_JUMP:
            instr_jump(one_instruction_bytes);
            return false;

        case INSTR_XCHG:
            instr_xchg(one_instruction_bytes);
            return false;

        case INSTR_ARIT:
            instr_arithmetic(one_instruction_bytes);
            return false;

        case INSTR_LOGIC:
            instr_logical(one_instruction_bytes);
            return false;

        case INSTR_SHIFT:
            instr_shift(one_instruction_bytes);
            return false;

        case INSTR_STORE:
            instr_store(one_instruction_bytes);
            return false;

        case INSTR_LOAD:
            instr_load(one_instruction_bytes);
            return false;

        default:
            break;
    }
    
    unsupported_instruction(one_instruction_bytes);
    return true; // Stop the execution because it's an unsupported instruction
}

void Emulator::assign_value_to_non_gpr_zero_reg(uint8_t index, uint32_t value)
{
    if (index > 0) // grp[0] is WIRED to 0
        gpr[index] = value;
}



/* ========================================================================= */
/* ===========================   WORK WITH MEMORY   ======================== */
/* ========================================================================= */

void Emulator::populate_memory(string input_hex_file_name)
{
    std::ifstream hex_file(input_hex_file_name); // Read from object file

    if ( ! hex_file.is_open())
    {
        cout << "\n\t======================="
             << "\n\t=== Emulator ERROR: ==="
             << "\n\t======================="
             << "\n\t\t"
             << "ERROR opening hex file: "
             << input_hex_file_name
             << "\n";

        exit(-1);
    }

    std::string line;
    while (std::getline(hex_file, line))
    {
        // Starting at index 0, including that character, take 8 characters
        std::string str_address = line.substr(0, 8);

        /* Explicit cast from string to "unsigned long"  */
        /* Implicit cast from "unsigned long" to uint8_t */
        //                          string    end    base
        uint32_t address = std::stoul(str_address, nullptr, 16);

        // Excluding the found character ':' and one whitespace after it.
        std::string str_bytes_part = line.substr(line.find(':') + 2);
        std::vector<uint8_t> bytes = parse_bytes(str_bytes_part);

        uint32_t curr_address = address;
        for (const auto& byte : bytes)
        {
            memory[curr_address] = byte;
            curr_address++;
        }
    }

    hex_file.close();
}


uint32_t Emulator::fetch_4bytes(uint32_t address)
{
    uint32_t value = 0;

    // 4B = 32bits --> uint32_t is 4B long
    for (int i = 0; i < 4; i++)
    {
        uint8_t byte = memory[address];

        value |= (static_cast<uint32_t>(byte) << (i * 8));

        address++; // It should increment only ONE
    }

    return value;
}


void Emulator::embed_4bytes(uint32_t address, uint32_t value)
{
    // 4B = 32bits --> uint32_t is 4B long
    for (int i = 0; i < 4; i++)
    {
        uint8_t byte = (value >> (i * 8)) & 0xFF;

        memory[address] = byte;
        address++;
    }
}





/* ========================================================================= */
/* ========================   TYPES OF INSTRUCTION   ======================= */
/* ========================================================================= */



/*


*/
void Emulator::instr_int()
{
    util_push(pc);
    util_push(status); // VUCE: So that 'iret' can do the reverse FIRST!!!

    cause = SOFTWARE_INTERRUPT; // "cause" represents the reason for interrupt
    mask_external_interrupts(); // DISABLE future interrupts

    // TODO: handleR
    pc = handle; // "handle" holds the address of the interrupt_routine
}


/*

    -----------------------------------------------------
    ----------------------- CALL ------------------------
    -----------------------------------------------------

    20 ab 0d dd - call 0x1EA                       | push pc; pc<=gpr[A]+gpr[B]+D 
    21 ab 0d dd - call 0xAABBCCDD or call labl     | push pc; pc<=mem32[gpr[A]+gpr[B]+D]


*/
void Emulator::instr_call(vector<uint8_t>& one_instruction_bytes)
{
    // We do NOT need the "op_code" here, but it's more orthogonal to write it

    /* Highest 8 bits (MSB)  */
    uint8_t op_code = (one_instruction_bytes[0] >> 4) & 0x0F;
    uint8_t MMMM    = (one_instruction_bytes[0] >> 0) & 0x0F;

    /* Second Highest 8 bits */
    uint8_t AAAA    = (one_instruction_bytes[1] >> 4) & 0x0F;
    uint8_t BBBB    = (one_instruction_bytes[1] >> 0) & 0x0F;

    /* Second Lowest 8 bits */
    uint8_t CCCC    = (one_instruction_bytes[2] >> 4) & 0x0F;
    uint8_t DDDD_H  = (one_instruction_bytes[2] >> 0) & 0x0F; // Highest 4 D bits

    /* Lowest 8 bits (LSB)  */
    uint8_t DDDD_M  = (one_instruction_bytes[3] >> 4) & 0x0F; // Mid    4 D bits
    uint8_t DDDD_L  = (one_instruction_bytes[3] >> 0) & 0x0F; // Lowest 4 D bits


    // You'll see, down below, why this is of type "int" and not uint16_t
    int offset_12bit = ( (DDDD_H << 8) & 0xF00) |
                       (((DDDD_M << 4) & 0x0F0) | (DDDD_L << 0) & 0x00F);


    /*
        At this point, in offset_12bit we'll have something like this:

            0x00000FDC  (in signd 12bit, it is -56)

        Since this is supposed to be read as the 2's complement in 12bits, that
        means 12th byte(12th LSb in this 32bits) is -2048.

        In 12bits, using 2's complement to represent negative values, we can
        have:

            from -2048 to 2047, i.e. from -2^16 to 2^16 - 1

        However, there are various problems with using uint16_t or short for
        this "offset_12bit".

        There is no "12bit type" in C/C++, thus in order to fit all 12, we MUST
        use 16 bits, but then that means 0x0FDC will NOT be a negative number,
        but some positive. Even in "short". In "short" the negative bit is 16th
        bit and it's -65536.

        In uint16_t, every bit is a positive bit.

        Conclusion - no 16bit type will represent 0xFDC as a negative number
        So, what should we do?

        First of all - what are we going to do with it?  We are going to be
        adding that negative value to the value of "pc".

        Since "pc" is of type uint32_t, it's not illogical to try and represent
        this number in 32bits as well. (obiously we cannot use UNSIGNED 32bit
        integer since we still want the negative number).

        Okay, signed 32bit type it is.  But how is: 0x00000FDC ever going to be
        represented as -56?

        It's not if you leave it that way, however in order to make it a
        negative value, we need to "extend the sign to the upper bits".

        That way, by adding F's to all of the MSbs(Most Significant bits), we
        are making sure the same value of -56 is represented now in 32 bits.


        If you still don't get it, let's try a simple example:
        Consider a SIGNED(negative) integer of 4 bits, of value -3.

        In memory it looks like this: 1 1 0 1
                                      ^ ^ ^ ^
                      ________________| | | |_________________
                      |             ____| |_____             |
                      |             |          |             |
                     -8             4          2             1


        So it's: -8 + 4 + 1 = -3

        What if, for some reason, we would like to represent -3 but in 16 bits?
        How would -3 look on SIGNED 8 bits aka "int8_t"?

        int8_t number = -3  would look like this:

                            1 1 1 1    1 1 0 1
                            ^ ^ ^ ^    ^ ^ ^ ^
                      ______| | | |_   | | | |
                      |     __| |  |   | | | |
                      |     |   |  |   | | | |
                    -128    64  32 16  8 4 2 1
                                       ^
                                       |
                                      This is now POSITIVE 8

        So it's: -128 + 64 + 32 + 16 + 8 + 4 + 1 = -3

        As you can notice, LOWER 4 bits ARE THE SAME!!!
                                        ~~~~~~~~~~~~

        That means, in order for us to represent a 12bit SIGNED integer to
        a 32bit SIGNED integer, all we have to do is "extend" it's leading,
        Most Significant bits.

        We're doing that by changing leading zeros to F.

    */
    // Check if the 12th bit (-2048 bit) is set in this 2's complement repres.
    if (offset_12bit & 0x800)
    {
        // we don't touch lower 12bits, to preserve the original value
        offset_12bit |= 0xFFFFF000; // Extend the sign to to the upper bits
    }

    util_push(pc);

    switch (MMMM) // Mode
    {
        case CALL_12LIT:
            pc = gpr[AAAA] + gpr[BBBB] + offset_12bit;
            break;

        case CALL_FROM_MEMORY:
            pc = fetch_4bytes(gpr[AAAA] + gpr[BBBB] + offset_12bit);
            break;

        default:
            unsupported_instruction(one_instruction_bytes);
            break;
    }
}

/*

    -----------------------------------------------------
    ----------------------- JUMPS -----------------------
    -----------------------------------------------------

    30 ab cd dd - jmp 0x1EA                        | pc <= gpr[A] + D
    31 ab cd dd - beq %r1, %r2, 0x1EA              | pc <= gpr[A] + D
    32 ab cd dd - bne %r1, %r2, 0x1EA              | pc <= gpr[A] + D
    33 ab cd dd - bgt %r1, %r2, 0x1EA              | pc <= gpr[A] + D

    38 ab cd dd - jmp 0xAABBCCDD or jmp labl                        | (pc <= mem32[grp[A] + D])
    39 ab cd dd - beq %r1, %r2, 0xAABBCCDD  or  beq %r1, %r2, labl  | (pc <= mem32[grp[A] + D])
    3A ab cd dd - bne %r1, %r2, 0xAABBCCDD  or  bne %r1, %r2, labl  | (pc <= mem32[grp[A] + D])
    3B ab cd dd - bgt %r1, %r2, 0xAABBCCDD  or  bgt %r1, %r2, labl  | (pc <= mem32[grp[A] + D])


*/
void Emulator::instr_jump(vector<uint8_t>& one_instruction_bytes)
{
    // We do NOT need the "op_code" here, but it's more orthogonal to write it

    /* Highest 8 bits (MSB)  */
    uint8_t op_code = (one_instruction_bytes[0] >> 4) & 0x0F;
    uint8_t MMMM    = (one_instruction_bytes[0] >> 0) & 0x0F;

    /* Second Highest 8 bits */
    uint8_t AAAA    = (one_instruction_bytes[1] >> 4) & 0x0F;
    uint8_t BBBB    = (one_instruction_bytes[1] >> 0) & 0x0F;

    /* Second Lowest 8 bits */
    uint8_t CCCC    = (one_instruction_bytes[2] >> 4) & 0x0F;
    uint8_t DDDD_H  = (one_instruction_bytes[2] >> 0) & 0x0F; // Highest 4 D bits

    /* Lowest 8 bits (LSB)  */
    uint8_t DDDD_M  = (one_instruction_bytes[3] >> 4) & 0x0F; // Mid    4 D bits
    uint8_t DDDD_L  = (one_instruction_bytes[3] >> 0) & 0x0F; // Lowest 4 D bits


    int offset_12bit = ( (DDDD_H << 8) & 0xF00) |
                       (((DDDD_M << 4) & 0x0F0) | (DDDD_L << 0) & 0x00F);

    // Check for the comment in "instr_call" for the explanation of this "if"
    // Check if the 12th bit (-2048 bit) is set in this 2's complement repres.
    if (offset_12bit & 0x800)
    {
        // we don't touch lower 12bits, to preserve the original value
        offset_12bit |= 0xFFFFF000; // Extend the sign to to the upper bits
    }


    switch (MMMM) // Mode
    {
        /* Literal 12bit */
        case JMP_12LIT:
            pc = gpr[AAAA] + offset_12bit;
            break;

        case BEQ_12LIT:
            if (gpr[BBBB] == gpr[CCCC])
            {
                pc = gpr[AAAA] + offset_12bit;
            }
            break;

        case BNE_12LIT:
            if (gpr[BBBB] != gpr[CCCC])
            {
                pc = gpr[AAAA] + offset_12bit;
            }
            break;

        case BGT_12LIT:
            if (static_cast<int>(gpr[BBBB]) > static_cast<int>(gpr[CCCC]))
            {
                pc = gpr[AAAA] + offset_12bit;
            }

            break;


        /* From Memory */
        case JMP_FROM_MEMORY:
            pc = fetch_4bytes(gpr[AAAA] + offset_12bit);
            // pc = gpr[AAAA] + offset_12bit;
            break;

        case BEQ_FROM_MEMORY:
            if (gpr[BBBB] == gpr[CCCC])
            {
                pc = fetch_4bytes(gpr[AAAA] + offset_12bit);
                // pc = gpr[AAAA] + offset_12bit;
            }
            break;

        case BNE_FROM_MEMORY:
            if (gpr[BBBB] != gpr[CCCC])
            {
                pc = fetch_4bytes(gpr[AAAA] + offset_12bit);
                // pc = gpr[AAAA] + offset_12bit;
            }
            break;

        case BGT_FROM_MEMORY:
            if (static_cast<int>(gpr[BBBB]) > static_cast<int>(gpr[CCCC]))
            {
                pc = fetch_4bytes(gpr[AAAA] + offset_12bit);
                // pc = gpr[AAAA] + offset_12bit;
            }
            break;


        default:
            unsupported_instruction(one_instruction_bytes);
            break;
    }
}



/*

    ----------------------------------------------------
    ----------------------- XCHG -----------------------
    ----------------------------------------------------

    40 0b c0 00 - xchg %r1, %r2   |   temp<=gpr[B]; gpr[B]<=gpr[C]; gpr[C]<=temp;


*/
void Emulator::instr_xchg(vector<uint8_t>& one_instruction_bytes)
{
    // We do NOT need the "op_code" here, but it's more orthogonal to write it

    /* Highest 8 bits (MSB)  */
    uint8_t op_code = (one_instruction_bytes[0] >> 4) & 0x0F; // UNUSED
    uint8_t MMMM    = (one_instruction_bytes[0] >> 0) & 0x0F;

    /* Second Highest 8 bits */
    uint8_t AAAA    = (one_instruction_bytes[1] >> 4) & 0x0F; // UNUSED
    uint8_t BBBB    = (one_instruction_bytes[1] >> 0) & 0x0F;

    /* Second Lowest 8 bits */
    uint8_t CCCC    = (one_instruction_bytes[2] >> 4) & 0x0F;
    uint8_t DDDD_H  = (one_instruction_bytes[2] >> 0) & 0x0F; // UNUSED

    /* Lowest 8 bits (LSB)  */
    uint8_t DDDD_M  = (one_instruction_bytes[3] >> 4) & 0x0F; // UNUSED
    uint8_t DDDD_L  = (one_instruction_bytes[3] >> 0) & 0x0F; // UNUSED


    int offset_12bit = ( (DDDD_H << 8) & 0xF00) |
                       (((DDDD_M << 4) & 0x0F0) | (DDDD_L << 0) & 0x00F);


    uint32_t temp = gpr[BBBB];
    assign_value_to_non_gpr_zero_reg(BBBB, gpr[CCCC]);
    assign_value_to_non_gpr_zero_reg(CCCC, temp);
    // gpr[BBBB] = gpr[CCCC]; // TODO: Check
    // gpr[CCCC] = temp;
}


/*

    -----------------------------------------------------
    -------------------- ARITHMETIC ---------------------
    -----------------------------------------------------

    50 ab c0 00 - add %r1, %r2    |   gpr[A]<=gpr[B] + gpr[C] 
    51 ab c0 00 - sub %r1, %r2    |   gpr[A]<=gpr[B] - gpr[C] 
    52 ab c0 00 - mul %r1, %r2    |   gpr[A]<=gpr[B] * gpr[C] 
    53 ab c0 00 - div %r1, %r2    |   gpr[A]<=gpr[B] / gpr[C] 


*/
void Emulator::instr_arithmetic(vector<uint8_t>& one_instruction_bytes)
{
    // We do NOT need the "op_code" here, but it's more orthogonal to write it

    /* Highest 8 bits (MSB)  */
    uint8_t op_code = (one_instruction_bytes[0] >> 4) & 0x0F; // NOT NEEDED HERE
    uint8_t MMMM    = (one_instruction_bytes[0] >> 0) & 0x0F;

    /* Second Highest 8 bits */
    uint8_t AAAA    = (one_instruction_bytes[1] >> 4) & 0x0F;
    uint8_t BBBB    = (one_instruction_bytes[1] >> 0) & 0x0F;

    /* Second Lowest 8 bits */
    uint8_t CCCC    = (one_instruction_bytes[2] >> 4) & 0x0F;
    uint8_t DDDD_H  = (one_instruction_bytes[2] >> 0) & 0x0F; // UNUSED

    /* Lowest 8 bits (LSB)  */
    uint8_t DDDD_M  = (one_instruction_bytes[3] >> 4) & 0x0F; // UNUSED
    uint8_t DDDD_L  = (one_instruction_bytes[3] >> 0) & 0x0F; // UNUSED


    int offset_12bit = ( (DDDD_H << 8) & 0xF00) |
                       (((DDDD_M << 4) & 0x0F0) | (DDDD_L << 0) & 0x00F);
    

    switch (MMMM)
    {
        case ADD:
            assign_value_to_non_gpr_zero_reg(AAAA, gpr[BBBB] + gpr[CCCC]);
            // gpr[AAAA] = gpr[BBBB] + gpr[CCCC];
            break;

        case SUB:
            assign_value_to_non_gpr_zero_reg(AAAA, gpr[BBBB] - gpr[CCCC]);
            // gpr[AAAA] = gpr[BBBB] - gpr[CCCC];
            break;

        case MUL:
            assign_value_to_non_gpr_zero_reg(AAAA, gpr[BBBB] * gpr[CCCC]);
            // gpr[AAAA] = gpr[BBBB] * gpr[CCCC];
            break;

        case DIV:
            if (gpr[CCCC] == 0)
            {
                cout << "\n\t=========================="
                     << "\n\t=== User program ERROR ==="
                     << "\n\t=========================="
                     << "\n\t\t"
                     << "Attempted to divide with 0. Please, fix the issue."
                     << "\n\n";

                exit(-1);
            }
            assign_value_to_non_gpr_zero_reg(AAAA, gpr[BBBB] / gpr[CCCC]);
            // gpr[AAAA] = gpr[BBBB] / gpr[CCCC];
            break;

        default:
            unsupported_instruction(one_instruction_bytes);
            break;
    }
}

/*

    -----------------------------------------------------
    ----------------------- LOGIC -----------------------
    -----------------------------------------------------

    60 ab c0 00 - not %r1         |   grp[A] <= ~grp[B]
    61 ab c0 00 - and %r1, %r2    |   gpr[A]<=gpr[B] & gpr[C] 
    62 ab c0 00 - or  %r1, %r2    |   gpr[A]<=gpr[B] | gpr[C] 
    63 ab c0 00 - xor %r1, %r2    |   gpr[A]<=gpr[B] ^ gpr[C]


*/
void Emulator::instr_logical(vector<uint8_t>& one_instruction_bytes)
{
    // We do NOT need the "op_code" here, but it's more orthogonal to write it

    /* Highest 8 bits (MSB)  */
    uint8_t op_code = (one_instruction_bytes[0] >> 4) & 0x0F; // NOT NEEDED HERE
    uint8_t MMMM    = (one_instruction_bytes[0] >> 0) & 0x0F;

    /* Second Highest 8 bits */
    uint8_t AAAA    = (one_instruction_bytes[1] >> 4) & 0x0F;
    uint8_t BBBB    = (one_instruction_bytes[1] >> 0) & 0x0F;

    /* Second Lowest 8 bits */
    uint8_t CCCC    = (one_instruction_bytes[2] >> 4) & 0x0F;
    uint8_t DDDD_H  = (one_instruction_bytes[2] >> 0) & 0x0F; // UNUSED

    /* Lowest 8 bits (LSB)  */
    uint8_t DDDD_M  = (one_instruction_bytes[3] >> 4) & 0x0F; // UNUSED
    uint8_t DDDD_L  = (one_instruction_bytes[3] >> 0) & 0x0F; // UNUSED


    int offset_12bit = ( (DDDD_H << 8) & 0xF00) |
                       (((DDDD_M << 4) & 0x0F0) | (DDDD_L << 0) & 0x00F);


    switch (MMMM)
    {
        case NOT:
            assign_value_to_non_gpr_zero_reg(AAAA, ~gpr[BBBB]);
            // gpr[AAAA] = ~gpr[BBBB];
            break;

        case AND:
            assign_value_to_non_gpr_zero_reg(AAAA, gpr[BBBB] & gpr[CCCC]);
            // gpr[AAAA] = gpr[BBBB] & gpr[CCCC];
            break;

        case OR:
            assign_value_to_non_gpr_zero_reg(AAAA, gpr[BBBB] | gpr[CCCC]);
            // gpr[AAAA] = gpr[BBBB] | gpr[CCCC];
            break;

        case XOR:
            assign_value_to_non_gpr_zero_reg(AAAA, gpr[BBBB] ^ gpr[CCCC]);
            // gpr[AAAA] = gpr[BBBB] ^ gpr[CCCC];
            break;

        default:
            unsupported_instruction(one_instruction_bytes);
            break;
    }
}


/*

    -----------------------------------------------------
    ----------------------- SHIFT -----------------------
    -----------------------------------------------------

    70 ab c0 00 - shl %r1, %r2    |   gpr[A]<=gpr[B] << gpr[C] 
    71 ab c0 00 - shr %r1, %r2    |   gpr[A]<=gpr[B] >> gpr[C] 

*/
void Emulator::instr_shift(vector<uint8_t>& one_instruction_bytes)
{
    // We do NOT need the "op_code" here, but it's more orthogonal to write it

    /* Highest 8 bits (MSB)  */
    uint8_t op_code = (one_instruction_bytes[0] >> 4) & 0x0F; // NOT NEEDED HERE
    uint8_t MMMM    = (one_instruction_bytes[0] >> 0) & 0x0F;

    /* Second Highest 8 bits */
    uint8_t AAAA    = (one_instruction_bytes[1] >> 4) & 0x0F;
    uint8_t BBBB    = (one_instruction_bytes[1] >> 0) & 0x0F;

    /* Second Lowest 8 bits */
    uint8_t CCCC    = (one_instruction_bytes[2] >> 4) & 0x0F;
    uint8_t DDDD_H  = (one_instruction_bytes[2] >> 0) & 0x0F; // UNUSED

    /* Lowest 8 bits (LSB)  */
    uint8_t DDDD_M  = (one_instruction_bytes[3] >> 4) & 0x0F; // UNUSED
    uint8_t DDDD_L  = (one_instruction_bytes[3] >> 0) & 0x0F; // UNUSED


    int offset_12bit = ( (DDDD_H << 8) & 0xF00) |
                       (((DDDD_M << 4) & 0x0F0) | (DDDD_L << 0) & 0x00F);

    
    switch (MMMM)
    {
        case SHL:
            assign_value_to_non_gpr_zero_reg(AAAA, gpr[BBBB] << gpr[CCCC]);
            // gpr[AAAA] = gpr[BBBB] << gpr[CCCC];
            break;

        case SHR:
            assign_value_to_non_gpr_zero_reg(AAAA, gpr[BBBB] >> gpr[CCCC]);
            // gpr[AAAA] = gpr[BBBB] >> gpr[CCCC];
            break;

        default:
            unsupported_instruction(one_instruction_bytes);
            break;
    }
}


/*
    -----------------------------------------------------
    ----------------------- STORE -----------------------
    -----------------------------------------------------

    80 ab cd dd - st %r1, 0x1EA or
                  st %r1, [%r2] or
                  st %r1, [%r2 + 0x1EA]   |  mem32[gpr[A]+gpr[B]+D]<=gpr[C] 

    81 ab cd dd - push %r1                |  gpr[A]<=gpr[A]+D; mem32[gpr[A]]<=gpr[C] 

    82 ab cd dd - st %r1, 0xAABBCCDD or
                  st %r1, labl            |  mem32[mem32[gpr[A]+gpr[B]+D]]<=gpr[C] 

*/
void Emulator::instr_store(vector<uint8_t>& one_instruction_bytes)
{
    // We do NOT need the "op_code" here, but it's more orthogonal to write it

    /* Highest 8 bits (MSB)  */
    uint8_t op_code = (one_instruction_bytes[0] >> 4) & 0x0F; // NOT NEEDED HERE
    uint8_t MMMM    = (one_instruction_bytes[0] >> 0) & 0x0F;

    /* Second Highest 8 bits */
    uint8_t AAAA    = (one_instruction_bytes[1] >> 4) & 0x0F;
    uint8_t BBBB    = (one_instruction_bytes[1] >> 0) & 0x0F;

    /* Second Lowest 8 bits */
    uint8_t CCCC    = (one_instruction_bytes[2] >> 4) & 0x0F;
    uint8_t DDDD_H  = (one_instruction_bytes[2] >> 0) & 0x0F; // Highest 4 D bits

    /* Lowest 8 bits (LSB)  */
    uint8_t DDDD_M  = (one_instruction_bytes[3] >> 4) & 0x0F; // Mid    4 D bits
    uint8_t DDDD_L  = (one_instruction_bytes[3] >> 0) & 0x0F; // Lowest 4 D bits


    int offset_12bit = ( (DDDD_H << 8) & 0xF00) |
                       (((DDDD_M << 4) & 0x0F0) | (DDDD_L << 0) & 0x00F);


    // Check for the comment in "instr_call" for the explanation of this "if"
    // Check if the 12th bit (-2048 bit) is set in this 2's complement repres.
    if (offset_12bit & 0x800)
    {
        // we don't touch lower 12bits, to preserve the original value
        offset_12bit |= 0xFFFFF000; // Extend the sign to to the upper bits
    }


    switch (MMMM)
    {
        case STORE_MEM_LIT__OR__MEM_REG__OR__MEM_REG_PLUS_LIT:
            embed_4bytes(gpr[AAAA] + gpr[BBBB] + offset_12bit, gpr[CCCC]);
            break;

        case STORE_PUSH:
            assign_value_to_non_gpr_zero_reg(AAAA, static_cast<int>(gpr[AAAA]) + offset_12bit);
            // gpr[AAAA] = static_cast<int>(gpr[AAAA]) + offset_12bit;
            embed_4bytes(gpr[AAAA], gpr[CCCC]);
            break;

        case STORE_MEM_MEM_LIT__OR__MEM_MEM_SYM:
        {
            uint32_t at_address = fetch_4bytes(gpr[AAAA] + gpr[BBBB] + offset_12bit);
            embed_4bytes(at_address, gpr[CCCC]);
            break;
        }


        default:
            unsupported_instruction(one_instruction_bytes);
            break;
    }
}



/*
    ----------------------------------------------------
    ----------------------- LOAD -----------------------
    ----------------------------------------------------

    90 ab cd dd - csrrd %cause, %r1         | gpr[A]<=csr[B] 

    91 ab cd dd - ld $0x1EA, %r1,
                  ld %r1, %r2               | gpr[A]<=gpr[B]+D 


    92 ab cd dd - ld $0xAABBCCDD, %r1    or
                  ld $labl, %r1          or
                  ld 0x1EA, %r1          or
    (addi. instr) ld 0xAABBCCDD, %r1     or (after, we'll also have: 92 11 00 00)
    (addi. instr) ld labl, %r1           or (after, we'll also have: 92 11 00 00)
                  ld [%r1], %r2          or
                  ld [%r1 + 0x1EA], %r2     | gpr[A]<=mem32[gpr[B]+gpr[C]+D]   


    93 ab cd dd - pop %r1                   | gpr[A]<=mem32[gpr[B]]; gpr[B]<=gpr[B]+D 

    94 ab cd dd - csrwr %r1, %cause         | csr[A]<=gpr[B] 

    95 ab cd dd - /
    96 ab cd dd - /

    97 ab cd dd - iret (2nd part)           | csr[A]<=mem32[gpr[B]]; gpr[B]<=gpr[B]+D 


*/
void Emulator::instr_load(vector<uint8_t>& one_instruction_bytes)
{
    // We do NOT need the "op_code" here, but it's more orthogonal to write it

    /* Highest 8 bits (MSB)  */
    uint8_t op_code = (one_instruction_bytes[0] >> 4) & 0x0F; // NOT NEEDED HERE
    uint8_t MMMM    = (one_instruction_bytes[0] >> 0) & 0x0F;

    /* Second Highest 8 bits */
    uint8_t AAAA    = (one_instruction_bytes[1] >> 4) & 0x0F;
    uint8_t BBBB    = (one_instruction_bytes[1] >> 0) & 0x0F;

    /* Second Lowest 8 bits */
    uint8_t CCCC    = (one_instruction_bytes[2] >> 4) & 0x0F;
    uint8_t DDDD_H  = (one_instruction_bytes[2] >> 0) & 0x0F; // Highest 4 D bits

    /* Lowest 8 bits (LSB)  */
    uint8_t DDDD_M  = (one_instruction_bytes[3] >> 4) & 0x0F; // Mid    4 D bits
    uint8_t DDDD_L  = (one_instruction_bytes[3] >> 0) & 0x0F; // Lowest 4 D bits


    int offset_12bit = ( (DDDD_H << 8) & 0xF00) |
                       (((DDDD_M << 4) & 0x0F0) | (DDDD_L << 0) & 0x00F);

    
    // Check for the comment in "instr_call" for the explanation of this "if"
    // Check if the 12th bit (-2048 bit) is set in this 2's complement repres.
    if (offset_12bit & 0x800)
    {
        // we don't touch lower 12bits, to preserve the original value
        offset_12bit |= 0xFFFFF000; // Extend the sign to to the upper bits
    }

    switch (MMMM)
    {
        case LOAD_CSRRD:
            assign_value_to_non_gpr_zero_reg(AAAA, csr[BBBB]);
            // gpr[AAAA] = csr[BBBB];
            break;

        case LOAD_LIT__OR__REG:
            assign_value_to_non_gpr_zero_reg(AAAA, gpr[BBBB] + offset_12bit);
            //gpr[AAAA] = gpr[BBBB] + offset_12bit;
            break;

        case LOAD_MEM_OFFST_TO_LIT__OR__MEM_LIT__OR__MEM_MEM_OFFST_TO_LIT__OR__MEM_REG__OR__MEM_REG_PLUS_LIT:
        {
            uint32_t val_from_mem = fetch_4bytes(gpr[BBBB] + gpr[CCCC] + offset_12bit);
            assign_value_to_non_gpr_zero_reg(AAAA, val_from_mem);

            // gpr[AAAA] = fetch_4bytes(gpr[BBBB] + gpr[CCCC] + offset_12bit);
            break;
        }

        case LOAD_POP_GPR:
        {
            // BBBB should be 14(i.e. "E") which is "sp" register
            uint32_t value_at_the_top_of_the_stack = fetch_4bytes(gpr[BBBB]);
            assign_value_to_non_gpr_zero_reg(AAAA, value_at_the_top_of_the_stack); // AAAA is reg_dst's index

            // Increment register "sp", which will decrease the Stack size
            assign_value_to_non_gpr_zero_reg(BBBB, gpr[BBBB] + offset_12bit);

            // gpr[AAAA] = fetch_4bytes(gpr[BBBB]);
            // gpr[BBBB] = gpr[BBBB] + offset_12bit;
            break;
        }

        case LOAD_CSRWR:
            csr[AAAA] = csr[BBBB] + offset_12bit;
            break;

        case LOAD_POP_CSR:
            csr[AAAA] = fetch_4bytes(gpr[BBBB]);

            // Increment register "sp", which will decrease the Stack size
            assign_value_to_non_gpr_zero_reg(BBBB, gpr[BBBB] + offset_12bit);

            // gpr[BBBB] = gpr[BBBB] + offset_12bit;
            break;


        default:
            unsupported_instruction(one_instruction_bytes);
            break;
    }
}
