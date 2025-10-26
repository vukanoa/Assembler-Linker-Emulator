#include <iostream>
#include <vector>
#include <unordered_map>
#include <cstdint>
#include <string>
#include <iomanip>
#include <fstream>

using namespace std;

#define EXTERNAL_SECTION "UND"
#define EMPTY -1

enum Mode {
    LIT, // IMMED
    SYM,
    MEM_LIT,
    MEM_SYM,
    REG,
    MEM_REG,
    MEM_REG_PLUS_LIT,
    MEM_REG_PLUS_SYM
};


struct Operand {
    uint8_t addr_mode;
    int literal;
    int reg;
    std::string symbol;
};


class Forward_Reference_Table {
public:
    uint32_t patch_address; // patch_offset
    int FRT_addend;         // - location_counter - 4

    std::string in_section;
    Forward_Reference_Table* next;

    // int jump_like = 0;
    // uint8_t code  = 0;

    Forward_Reference_Table(uint32_t patch_address,
                            int FRT_addend,
                            std::string in_section,
                            Forward_Reference_Table* next=nullptr)
                            // int jump_like=-1,
                            // uint8_t code=0)
        : patch_address(patch_address),
          FRT_addend(FRT_addend),
          in_section(in_section),
          next(next)
          // jump_like(jump_like),
          // code(code)

    {}
};


class Symbol_Table_Entry {
public:
    uint32_t  value;
    string    in_section;
    bool      global;
    bool      defined; // True once we find the definition of this symbol

    Forward_Reference_Table* flink_head = nullptr;

    /* Constructors */
    Symbol_Table_Entry () {}

    Symbol_Table_Entry (bool global, bool defined)
        : global(global), defined(defined)
    {}

    Symbol_Table_Entry (int value, string in_section, bool global, bool defined)
        : value(value), in_section(in_section), global(global), defined(defined)
    {}
};

enum RELOC_TYPE {
    R_GLOB_UND = 0,
    R_LOC
};

class Relocation_Table_Entry {
public:
    uint16_t offset;
    uint8_t  type;    //       R_GLOB_UND = 0         |            R_LOC = 1
    string   symbol;
    int      addend;


    Relocation_Table_Entry (uint16_t offset, uint8_t type, string symbol, int addend)
        : offset(offset), type(type), symbol(symbol), addend(addend)
    {}
};


class Section_Table_Entry {
public:
    string name;
    vector<uint8_t> data;

    vector<Relocation_Table_Entry*> relocations;

    // Pools of literals/values that can't fit in 12 bits
    unordered_map<uint32_t, uint32_t> literal_pool;
    unordered_map<string, uint32_t> symbol_pool;

    int length = 0; // TODO: Maybe change this to uint32_t??

    /* Constructors */
    Section_Table_Entry() {}
    Section_Table_Entry(string name) : name(name) {}


    /* Section Table Entry's functions */
    void embed_bytes             (std::vector<uint8_t> bytes);
    void embed_literal           (uint32_t literal);
    void embed_literal_at_offset (uint32_t literal, uint32_t offset_in_section);

    void assign_offsets_to_literals        ();
    void assign_offsets_to_symbol_literals ();

    void embed_all_literals_at_the_end_of_the_section ();

    bool exists_in_literal_pool (uint32_t literal);
    bool exists_in_symbol_pool  (string symbol);

    void fix_2_bytes (uint16_t value_of_defined_symbol_or_offset_to_literal,
                      uint32_t patch_address,
                      int FRT_addend);
};



class Assembler {
public:
    static Assembler& getInstance() // Singleton Design-Pattern
    {
        static Assembler instance;
        return instance;
    }

private:
    Assembler() {}; // Private Constructor

public:
    ~Assembler();
    Assembler(Assembler const &) = delete;      // Don't Implement
    void operator=(Assembler const &) = delete; // Don't Implement

    /* Constants */
    const uint8_t UNUSED               = 0x00;
    const uint8_t ONE_INSTRUCTION_SIZE = 0x04;

    const uint8_t OFFSET_TO_LITERAL_PART_OF_INSTRUCTION = 2;

    /* Special registers */
    const uint8_t SP_IDX = 14;
    const uint8_t PC_IDX = 15;

    std::string   output_object_file_name = "";
    std::ofstream output_object_file;

    int location_counter = 0;

    Section_Table_Entry* curr_section = nullptr;

    /* Tables */
    unordered_map<string, Symbol_Table_Entry*>  symbol_table;
    unordered_map<string, Section_Table_Entry*> section_table;

    unordered_map<uint32_t, Forward_Reference_Table*> umap_literals_FRTList;

    
    std::vector<std::string> sections_in_order;
// ----------------------------------------------------------------------------

    /* ******************************* */
    /* *** Miscellaneous functions *** */
    /* ******************************* */

    /* ----------- */
    /* - Helpers - */
    /* ----------- */
    // bool     fits_in_12_bits         (int number);
    bool     fits_in_12_bits         (uint32_t number);
    bool     exists_in_symbol_table  (std::string symbol);
    void     check_section           ();
    uint16_t negative_value          (uint16_t value);
    void     remove_from_symbol_pool (string label);


    /* ---------- */
    /* - Printers */
    /* ---------- */

    std::string format_byte (uint8_t byte);
    void print_symbol_table ();
    void print_relocations  ();
    void print_data         ();

    /* ------------------------- */
    /* - Pertains to Object File */
    /* ------------------------- */
    void new_object_file_name(std::string file_name);

    void append_section_table_info_and_its_relocations_to_object_file
         (Section_Table_Entry* section_table_entry);

    void append_symbol_table_info_to_object_file
         (unordered_map<string, Symbol_Table_Entry*>& symbol_table);



    /* ------------- */
    /* - Relocations */
    /* ------------- */
    void make_relocation_entry                (string str_symbol, uint32_t offset);
    void make_relocations_for_symbol_literals ();


    /* --------------- */
    /* - Backpatches - */
    /* --------------- */

    void small_backpatching(Forward_Reference_Table*& flink,
                            uint32_t value_of_defined_symbol_or_offset_to_literal);

    void final_backpatching();



// ----------------------------------------------------------------------------

    void label (std::string label);

    /* *************************************** */
    /* * Directives (Most do NOT produce data) */
    /* *************************************** */
    void directive_global   (std::vector<std::string> vec_symbols);
    void directive_extern   (std::vector<std::string> vec_symbols);
    void directive_section  (std::string str_name);
    void directive_word     (std::string str_symbol); // Produce data
    void directive_word_lit (uint32_t literal);       // Produce data
    void directive_skip     (int bytes);              // Produce data
    void directive_end      ();

// ----------------------------------------------------------------------------

    /* *****************************/
    /* Instructions (Produce data) */
    /* *****************************/
    void instr_halt  ();
    void instr_int   ();
    void instr_iret  ();
    void instr_call  (Operand  operand);
    void instr_ret   ();
    void instr_jmp   (Operand  operand);
    void instr_beq   (uint32_t reg_1  , uint32_t reg_2  , Operand operand);
    void instr_bne   (uint32_t reg_1  , uint32_t reg_2  , Operand operand);
    void instr_bgt   (uint32_t reg_1  , uint32_t reg_2  , Operand operand);
    void instr_push  (uint32_t reg_src);
    void instr_pop   (uint32_t reg_dst);
    void instr_xchg  (uint32_t reg_src, uint32_t reg_dst);
    void instr_add   (uint32_t reg_src, uint32_t reg_dst);
    void instr_sub   (uint32_t reg_src, uint32_t reg_dst);
    void instr_mul   (uint32_t reg_src, uint32_t reg_dst);
    void instr_div   (uint32_t reg_src, uint32_t reg_dst);
    void instr_not   (uint32_t reg);
    void instr_and   (uint32_t reg_src, uint32_t reg_dst);
    void instr_or    (uint32_t reg_src, uint32_t reg_dst);
    void instr_xor   (uint32_t reg_src, uint32_t reg_dst);
    void instr_shl   (uint32_t reg_src, uint32_t reg_dst);
    void instr_shr   (uint32_t reg_src, uint32_t reg_dst);
    void instr_ld    (Operand  opr_src, uint32_t reg_dst);
    void instr_st    (uint32_t reg_src, Operand  opr_dst);
    void instr_csrrd (uint32_t reg_dst, uint32_t csr);
    void instr_csrwr (uint32_t reg_src, uint32_t csr);
};
