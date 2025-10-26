#include "../inc/assembler.hpp"

/* ========================================================================= */
/* ========================================================================= */
/* ===================                                  ==================== */
/* ===================            DISCLAIMER  (!!!)     ==================== */
/* ===================                                  ==================== */
/* ========================================================================= */
/* ========================================================================= */

/*
    This file has more than 5000 lines, which raises the question - Why?
    Why didn't I separate it into more files?

    The reason for so many lines is NOT abnormal amount of code. The reason is:
        1. Formatting style(for the sake of readability)

        2. Most of the lines are VERY detailed comments that explain what is
           happening IN DEPTH alongside drawings that are done using ASCII
           characters!

           Read from line 409 up until line 657, in this file, to see what I'm
           talking about.
*/










/* ========================================================================= */
/* =============================   SECTION   =============================== */
/* ========================================================================= */


void Section_Table_Entry::embed_bytes (std::vector<uint8_t> bytes)
{
    for (const uint8_t& byte : bytes)
        data.push_back(byte);
}


void Section_Table_Entry::embed_literal (uint32_t literal)
{
    for (int i = 0; i < 4; i++)
    {
        uint8_t byte = (literal >> (i * 8)) & 0xFF;
        data.push_back(byte);
    }
}


void
Section_Table_Entry::embed_literal_at_offset (uint32_t literal, uint32_t offset_in_section)
{
    // 4 = 32bits --> size of literal constant
    for (int i = 0; i < 4; i++)
    {
        uint8_t byte = (literal >> (i * 8)) & 0xFF;

        data[offset_in_section] = byte;
        offset_in_section++;
    }
}


void
Section_Table_Entry::fix_2_bytes(uint16_t value_of_defined_symbol_or_offset_to_literal,
                                 uint32_t patch_address,
                                 int FRT_addend)
{
    int final_offset = value_of_defined_symbol_or_offset_to_literal + FRT_addend;

    // Fix only LOWER 12 bits in these 2B
    data[patch_address + 0] |= (final_offset >> 8) & 0x0F;
    data[patch_address + 1] |= (final_offset >> 0) & 0xFF;
}


void Section_Table_Entry::assign_offsets_to_literals ()
{
    for (auto& entry : literal_pool)
    {
        // uint32_t& literal        = entry.first;
        uint32_t& offset_in_section = entry.second;

        offset_in_section = length;
        length += 4;
    }
}


void Section_Table_Entry::assign_offsets_to_symbol_literals ()
{
    for (auto& entry : symbol_pool)
    {
        const string& symbol_literal    = entry.first;
        uint32_t&     offset_in_section = entry.second;

        offset_in_section = length;
        length += 4;
    }
}

void Section_Table_Entry::embed_all_literals_at_the_end_of_the_section ()
{
    for (const auto& entry : literal_pool)
    {
        const uint32_t& literal           = entry.first;
        const uint32_t& offset_in_section = entry.second;

        embed_literal_at_offset(literal, offset_in_section);
    }
}

// If it does NOT exist, then create literal_pool[literal] = EMPTY;
bool Section_Table_Entry::exists_in_literal_pool(uint32_t literal)
{
    return literal_pool.find(literal) != literal_pool.end();
}

// If it does NOT exist, then create symbol_pool[literal] = EMPTY;
bool Section_Table_Entry::exists_in_symbol_pool(string symbol)
{
    return symbol_pool.find(symbol) != symbol_pool.end();
}





/* ========================================================================= */
/* ============================   ASSEMBLER   ============================== */
/* ========================================================================= */

Assembler::~Assembler()
{

}

/* ******************************* */
/* *** Miscellaneous functions *** */
/* ******************************* */

/* ----------- */
/* - Helpers - */
/* ----------- */


bool Assembler::fits_in_12_bits(uint32_t number)
{
    //             /* 0x800 */       /* 0x7FF */
    // return number >= -2048 && number <= 2047;

    // When it was uint32_t
    return number <= 0xFFF;
}


bool Assembler::exists_in_symbol_table(std::string symbol)
{
    return symbol_table.find(symbol) != symbol_table.end();
}


void Assembler::check_section ()
{
    if (curr_section == nullptr)
    {
        std::cout << "\n\tSemantics error! You must first open a section!\n";
        exit(-1);
    }
}

uint16_t Assembler::negative_value(uint16_t value)
{
    return ~(value) + 1;
}


void Assembler::remove_from_symbol_pool(string label)
{
    curr_section->symbol_pool.erase(label);
}



/* ----------------- */
/* --- Printers- --- */
/* ----------------- */


std::string Assembler::format_byte(uint8_t byte)
{
    std::ostringstream out;

    out << std::setfill('0')
        << std::setw(2)
        << std::hex
        << static_cast<int>(byte)
        << " ";

    return out.str();
}


void Assembler::print_symbol_table()
{
    std::cout << "\n\t======================================================"
              << "\n\t==================== SYMBOL TABLE ===================="
              << "\n\t======================================================";

    std::cout << std::left
              << std::setw(12) << "\n\tSymbol"
              << std::setw(12) << "value"
              << std::setw(12) << "in_section"
              << std::setw(12) << "global"
              << std::setw(12) << "defined"
              << std::setw(12) << "flink";

    for (const auto& entry : symbol_table)
    {
        const string& name = entry.first;
        const Symbol_Table_Entry* st_entry = entry.second;

        std::cout << std::left
                  << std::setw(12) << ("\n\t" + name)
                  << std::setw(12) << st_entry->value
                  << std::setw(12) << st_entry->in_section
                  << std::setw(12) << (st_entry->global     ? "true" : "/")
                  << std::setw(12) << (st_entry->defined    ? "true" : "/")
                  << std::setw(12) << (st_entry->flink_head ? "*"    : "nullptr");
    }

    std::cout << "\n";
}


void Assembler::print_relocations()
{
    std::cout << "\n\t================================================="
              << "\n\t================== RELOCATIONS =================="
              <<  " for section: " << curr_section->name
              << "\n\t=================================================";

    std::cout << std::left
              << std::setw(15) << "\n\tOffset"
              << std::setw(15) << "type"
              << std::setw(15) << "symbol"
              << std::setw(15) << "addend";


    for (const auto& rel_entry : curr_section->relocations)
    {
        uint32_t value = rel_entry->type; // TODO: WTF?
        std::cout << std::left     << "\n\t"
                  << std::setw(15) << rel_entry->offset
                  << std::setw(15) << (rel_entry->type == 0 ? "R_GLOB_UND" : "R_LOC")
                  << std::setw(15) << rel_entry->symbol
                  << std::setw(15) << rel_entry->addend;
    }

    std::cout << "\n";
}


void Assembler::print_data()
{
    std::cout << "\n\t=========================================="
              << "\n\t================== DATA =================="
              <<  " for section: " << curr_section->name
              << "\n\t==========================================";

    std::cout << "\n\t"; // Initial alignment

    const uint8_t group_size  = 4;
    const uint8_t line_groups = 4;
    uint8_t count = 0;

    // for (int i = 0; i < curr_section->data.size(); i++) // w/o pools
    for (int i = 0; i < curr_section->length; i++)
    {
        std::cout << format_byte(curr_section->data[i]);

        if (count == 7)
        {
            count = 0;
            std::cout << "\n\t";
        }
        else
        {
            if (count == 3)
                std::cout << "   ";
            count++;
        }
    }

    std::cout << "\n";
}


/* --------------------------- */
/* - Pertains to Object File - */
/* --------------------------- */


void Assembler::new_object_file_name(std::string file_name)
{
    output_object_file_name = file_name;
}


void Assembler::append_section_table_info_and_its_relocations_to_object_file
     (Section_Table_Entry* section_table_entry)
{
    output_object_file << section_table_entry->name   << "\n";  // Name
    output_object_file << section_table_entry->length << "\n";  // Length

    /* Data */
    // for (const uint8_t& byte : section_table_entry->data)
    for (int i = 0; i < section_table_entry->length; i++)
    {
        uint8_t byte = section_table_entry->data[i];

        output_object_file << std::setw(2)
                           << std::setfill('0')
                           << std::hex
                           << static_cast<int>(byte)
                           << " "
                           << std::dec;
    }
    output_object_file << "\n";

    output_object_file << "--- RELOCATIONS --- [offset type symbol addend]\n";

    for (const auto& relocation_table_entry : section_table_entry->relocations)
    {
        uint16_t offset = static_cast<uint16_t>(relocation_table_entry->offset);
        uint8_t  type   = static_cast<uint8_t>(relocation_table_entry->type);
        string   symbol = relocation_table_entry->symbol;
        int      addend = static_cast<int>(relocation_table_entry->addend);

        output_object_file << offset
                           << " "
                           // << (type == 0 ? "R_GLOB_UND" : "R_LOC")
                           << (type == 0 ? "0" : "1")
                           << " "
                           << symbol
                           << " "
                           << addend
                           << "\n";
    }

    output_object_file << "==============================\n"; // 30 ='s
}


void Assembler::append_symbol_table_info_to_object_file
     (unordered_map<string, Symbol_Table_Entry*>& symbol_table)
{
    output_object_file << "----- SYMBOL TABLE ----- [sym val sec def]\n";
    // symbol    value    in_section    defined

    for (const auto& umap_entry : symbol_table)
    {
        const string              symbol             = umap_entry.first;
        const Symbol_Table_Entry* symbol_table_entry = umap_entry.second;

        if (symbol_table_entry->global)
        {
            uint32_t value      = symbol_table_entry->value;
            string   in_section = symbol_table_entry->in_section;
            bool     defined    = symbol_table_entry->defined;

            output_object_file << symbol << " "
                               << value  << " ";

            if (in_section == "" || in_section == EXTERNAL_SECTION)
                output_object_file << EXTERNAL_SECTION << " ";
            else
                output_object_file << in_section << " ";

            output_object_file << defined
                               << "\n";
        }
    }
}




/* ------------- */
/* - Relocations */
/* ------------- */

/*
    "offset" field is always the same no matter the type of the Relocation.

    It says:"Starting from which byte, from the beginning of this section, do
    we need fix next 4B?"


-------------------------------------------------------------------------------

    ************************
    *** Type: R_GLOB_UND ***
    ************************

    If some symbol is global or Imported from another module(using .extern),
    then Relocation_Table_Entry we are going to use:

        Type: R_GLOB_UND

    Which means that the "symbol" field in Relocation_Table_Entry will be the
    name of the symbol itself.

    Since now we're using R_GLOB_UND, and NOT R_LOC, we don't have to worry
    about field "addend".

    After the Linker arranges sections, we'll simply embed the value of the
    symbol from field "symbol". We'll actually take the value of that symbol
    from the Symbol_Table_Entry and add it to the absolute address Linker
    decided for that specific section in which the symbol is defined.

    That's why the fixing will be done ONLY AFTER the Linker is FINISHED with
    all the arrangements of sections.


     Example:
         .global donut
         .section first_sec
                 .word 0xAABB
                 jmp donut
                 .skip 3

         .section second_sec
                 .long 7
                 .skip 12
         donut:            <------------ "donut" is defined after 16B in <----
                 ...                     "second_sec", therefore, once the   |
                                         Linker gives the final address to   |
    Relocation Table:  (Type: R_32)      "second_sec", then it will add 16   |
    +---------------------------------   to that address and that will be    |
    |  offset  |  symbol  |  addend  |   the global value of symbol "donut". |
    +----------+----------+----------+                                       |
    |    9     |   donut  |    0     |                                       |
    +----|-----+-----|----+----------+                                       |
         |           |_______________________________________________________|
 ________|
 |
 |         #first_sec's content
 |   00:   BB AA 30 F0   0X XX 00 00
 |   08:   00 ?? ?? ??   ??
 |            ~~
 |            ^
 |            |
 |____________|

    30 - OP_CODE and MODE
    F0 - 'F' is 15 which is r15 which is gpr15 which is PC register, 0 s unused
    0X - Higher 4 bits of the offset until the symbol_pool from PC address in B
    XX - Lower  8 bits of the offest untli the symbol_pool from PC address in B


    ?? ?? ?? ??    - Is what Relocation will FIX after the Linking process.

    Linker will know the absolute value of this global and/or extern symbol.
    It will surely be inside some section, therefore that final value will be
    embeded into the symbol_pool.


    That global value of "donut" will NOT be embeded in the "jmp instruction",
    instead what I do in this assembler is - whenever there is a MEM_SYM or
    even SYM addr_mode, I will never embed those literal values inside the
    instruction itself. Instead what I'll do I'll ALWAYS embed PC relative
    offset to symbol_pool which resides after the entire content of the current
    section and after the literal_pool.

    As I've been saying in every MEM_SYM and SYM addr_mode in instructions:

    However since this addressing mode of, FOR EXAMPLE, "jmp instruction" uses
    a symbol, then the final value of symbol will be embeded at the end of the
    section, after the literal_pool which comes immediately after the section
    content.


                                    jmp my_label
                                        ~~~~~~~~
                                          ^
                                __________|
                                |
                            my_label's value will be at the symbol_pool, after
                            the entire content of this current section and
                            after the literal_pool.

                            It will become this: (%r15 is pc)
                            (0xDDD is an offset from current PC to value that
                            is stored at the end of the section, after the
                            literal_pool)

                                   jmp [%r15 + 0xDDD]
                                       ~~~~~~~~~~~~~~
                                             ^
                                    _________|
                                    |
                  **General**       |                       **Literal**
                                    |
                jmp operand ---------                     | pc <= operand;


    Therefore, it will be coded like this:

        30 - OP_CODE and MODE
        F0 - F is equal to 15 and r15 is gpr15 and gpr15 is PC register

        30 F0 0D DDD

    Where 0xDDD is the offset from the current value of PC until the symbolic
    literal inside the "symbol_pool" at the end of the section "first_sec".

-------------------------------------------------------------------------------

    ********************
    *** Type: R_LOC ****
    ********************

    If some symbol is local, meaning it is NOT declared .global and it is NOT
    declared .extern, then in the Relocation_Table_Entry we are going to use:

        Type: R_LOC

    Which means that the "symbol" field in Relocation_Table_Entry won't be the
    name of the symbol itself, but the name of the "in_section", i.e. the
    section in which that local symbol is defined.

    Since in PC_LOC type of Relocation we're using "in_section" in "symbol"
    field and not the symbol itself, that means that we need to prove the
    offset of that symbol within the "in_section" section.

    i.e. "addend" field in Relocation Entry will be the offset of this local
    symbol found in section "in_section".

    After the Linker arranges sections, we'll add "addend" value to the
    absolute address of "in_section" section and we'll embed those 4 bytes
    beginning at "offset" byte. (This "offset" is the one from the Relocation
    Entry)



    Example:
        .section first_sec
                .word 0xAABBCCDD
                jmp cards
                ...
                ...
                ...

        .section second_sec
                .skip 12
        cards:             <------------ "cards" is defined after 12B in <---
                                         section "second_sec"               |
            ...                                                             |
                                                                            |
    We'll have this:                                                        |
                                                                            |
    Relocation Table:  (Type: R_PC32)                                       |
    +-----------------------------------                                    |
    |  offset  |  symbol    |  addend  |                                    |
    +----------+------------+----------+                                    |
    |    8     | second_sec |    12    |                                    |
    +----|-----+-----|------+-----|----+                                    |
  _______|           |____________|_________________________________________|
 |
 |   00:   DD CC BB AA   30 F0 0X XX
 |   08:   ?? ?? ?? ??   00 00 00 00
 |         ~~
 |         ^
 |         |
 |_________|


    DD - Lowest bits of literal 0xAABBCCDD, it's written on address 00, because
         it's a little endian.

    CC - 2nd Lowest  byte of that literal

    BB - 2nd Highest byte of that literal

    AA - Highest bits of literal 0xAABBCCDD


    30 - OP_CODE and MODE
    F0 - 'F' is 15 which is r15 which is gpr15 which is PC register, 0 s unused
    0X - Higher 4 bits of the offset until the symbol_pool from PC address in B
    XX - Lower  8 bits of the offest untli the symbol_pool from PC address in B


    ?? ?? ?? ??    - Is what Relocation will FIX after the Linking process.

    Linker will take the absolute and final address of section in which the
    symbol "cards" is defined in and it will add "addend" to it.


    This symbol literal "cards" will NOT be embedded in the, for example, "jmp
    instruction", instead what I do in this assembler is - whenever there is a
    MEM_SYM or even SYM addr_mode, I will never embed those literal values
    inside the instruction itself. Instead what I'll do I'll ALWAYS embed PC
    relative offset to symbol_pool which resides after the entire content of
    the current section and after the literal_pool.

    As I've been saying in every MEM_SYM and SYM addr_mode in instructions:

    However since this addressing mode of, FOR EXAMPLE, "jmp instruction" uses
    a symbol, then the final value of symbol will be embeded at the end of the
    section, after the literal_pool which comes immediately after the section
    content.


                                    jmp my_label
                                        ~~~~~~~~
                                          ^
                                __________|
                                |
                            my_label's value will be at the symbol_pool, after
                            the entire content of this current section and
                            after the literal_pool.

                            It will become this: (%r15 is pc)
                            (0xDDD is an offset from current PC to value that
                            is stored at the end of the section, after the
                            literal_pool)

                                   jmp [%r15 + 0xDDD]
                                       ~~~~~~~~~~~~~~
                                             ^
                                    _________|
                                    |
                  **General**       |                       **Literal**
                                    |
                jmp operand ---------                     | pc <= operand;


    Therefore, it will be coded like this:

        30 - OP_CODE and MODE
        F0 - F is equal to 15 and r15 is gpr15 and gpr15 is PC register

        30 F0 0D DDD

    Where 0xDDD is the offset from the current value of PC until the symbolic
    literal inside the "symbol_pool" at the end of the section "first_sec".

*/


/*
    for (auto &file_entry : sections)
    {
        for (auto &section : file_entry.second)
        {
            for (auto &reloc : section.relocations)
            {
                if (symbol_table.find(reloc.symbol) != symbol_table.end())
                {
                    write_word(section.name,
                               reloc.offset + section.location,
                               symbol_table[reloc.symbol].value);
                }
                else
                {
                    // This one WON'T exist in Linker's Symbol table because
                    // ONLY ONLY ONLY GLOBal symbol will persevere.
                    // ^^^^^^^^^^^^^^

                    write_word(section.name,
                               reloc.offset + section.location,
                               section.location + reloc.addend);
                }
            }
        }
    }


*/


void Assembler::make_relocation_entry(string str_symbol, uint32_t offset)
{

    Symbol_Table_Entry*      symbol_table_entry = symbol_table[str_symbol];
    Relocation_Table_Entry*  relocation_entry;

    if (symbol_table_entry->global || ! symbol_table_entry->defined)
    {
        // TYPE: R_GLOB_UND
        relocation_entry = new Relocation_Table_Entry(offset,      // offset
                                                      R_GLOB_UND,  // type
                                                      str_symbol,  // symbol
                                                      0);          // addend
    }
    else
    {
        // TYPE: R_LOC
        relocation_entry = new Relocation_Table_Entry(offset,                        // offset
                                                      R_LOC,                         // type
                                                      symbol_table_entry->in_section,// symbol
                                                      symbol_table_entry->value);    // addend
    }


    check_section(); // curr_section must NOT be nullptr

    curr_section->relocations.push_back(relocation_entry);

}

void Assembler::make_relocations_for_symbol_literals()
{
    for (auto entry : curr_section->symbol_pool)
    {
        string str_symbol = entry.first;
        uint32_t   offset = entry.second;

        make_relocation_entry(str_symbol, offset);
    }
}


/* --------------- */
/* - Backpatches - */
/* --------------- */


/*
    Everytime we find a definition of some label and once the field "defined"
    is changed from false to true, we perform small_backpatching.

    A small_backpatching's job is quite simple:

    For that symbol(i.e. entry in the symbol_table), we are "iterating" through
    the Singly-Linked-List point by pointer "flink" of type
    "Forward_Reference_Table" and all we do is - Every "patch_address" in that
    section is filled with current value of the symbol (of this, now, DEFINED
    symbol), which is essentially field "value" from symbol_table(which itself
    is an offset from the beginning of the section in which it is defined).

    In this function that value is named "value_of_defined_symbol_or_offset_to_literal".

    As we're doing this, we are freeing memory, i.e. we're deleting
    Forward_Reference_Table objects one-by-one, as we're done processing them.

    At the end, once we're finished with a small_backpatching, field
    "flink", for this symbol in the symbol_table, MUST be nullptr.

    We're able to Free Memory because "flink" is passed as a:
        REFERENCE to pointer.

*/
void Assembler::small_backpatching(Forward_Reference_Table*& flink,
                                   uint32_t value_of_defined_symbol_or_offset_to_literal)

{
    while (flink)
    {
        // Fix the part of the instruction that wasn't able to be assembled
        curr_section->fix_2_bytes(value_of_defined_symbol_or_offset_to_literal,
                                 flink->patch_address,
                                 flink->FRT_addend);

        // if (flink->jump_like > -1)
        // {
        //     curr_section->data[flink->patch_address - 2] = flink->code;
        // }


        Forward_Reference_Table* next = flink->next;

        // Delete from memory without Memory Leak
        flink->next = nullptr;
        delete flink;

        flink = next;
    }
}


/*
    In final(BIG) backpatching we have to check if every global symbol is
    defined, because we're exporting every symbol we declared global,
    therefore, it must be defined once we're done parsing the entire file.

    Linker:
    Afterwards, Linker will be able to embed the correct value of the symbol
    after it reorders sections and after it finds out the full address of
    every symbol. That's why we need those Relocation_Table_Entries.

*/
void Assembler::final_backpatching ()
{
    for (const auto umap_table : symbol_table)
    {
        const std::string          symbol_name        = umap_table.first;
        const Symbol_Table_Entry*  symbol_table_entry = umap_table.second;

        // If it's GLOBAL and it's NOT defined while NOT in EXTERNAL SECTION
        if (symbol_table_entry->global  == true  &&
            symbol_table_entry->defined == false &&
            symbol_table_entry->in_section != EXTERNAL_SECTION)
        {
            std::string input_file_name = output_object_file_name;
            input_file_name.back() = 's'; // because input files are "name.s"

            cout << "\n\t========================"
                 << "\n\t=== Assembler ERROR: === In Final Backpatching:"
                 << "\n\t========================"
                 << "\n\t\tSymbol \""
                 << symbol_name
                 << "\" has been declared .global, "
                 << "\n\t\tbut it is NOT defined in file: \""
                 << input_file_name
                 << "\""
                 << "\n\t\tand it is NOT not an Extern symbol!"
                 << "\n\n";

            exit(-1);
        }
        else if (symbol_table_entry->defined == false &&
                 symbol_table_entry->in_section != EXTERNAL_SECTION)
        {
            std::string input_file_name = output_object_file_name;
            input_file_name.back() = 's'; // because input files are "name.s"


            cout << "\n\t========================"
                 << "\n\t=== Assembler ERROR: === In Final Backpatching:"
                 << "\n\t========================"
                 << "\n\t\tSymbol \""
                 << symbol_name
                 << "\" is NOT defined in file: \""
                 << input_file_name
                 << "\""
                 << "\n\t\tand it is NOT not an Extern symbol!"
                 << "\n\n";

            exit(-1);
        }
    }
}




// ----------------------------------------------------------------------------


/* ************* */
/* *** Label *** */
/* ************* */

void Assembler::label (std::string label)
{
    /* --printing-- */
    // std::cout << "\n\t" << "LABEL: " << label << "\n";

    if (exists_in_symbol_table(label))
    {
        if (symbol_table[label]->defined)
        {
            cout << "\n\t========================"
                 << "\n\t=== Assembler ERROR: ==="
                 << "\n\t========================"
                 << "\n\tMultiple definitions! Symbol: \""
                 << label
                 << "\""
                 << "\n\n";

            exit(-1);
        }

        check_section(); // curr_section must NOT be nullptr

        symbol_table[label]->value      = location_counter;
        symbol_table[label]->defined    = true;
        symbol_table[label]->in_section = curr_section->name;


        /*
           Once the label gets defined and if it's a LOCAL symbol change every
           Relocation_entry with that symbol from R_GLOBAL_UND to R_LOC and
           change symbol to the name of the current section, the one it is
           defined in.

           Iterate through all relocations in EVERY section this Assembler has
        */
        for (auto& name_and_entry : section_table)
        {
            Section_Table_Entry* section_table_entry = name_and_entry.second;

            for (auto& relocation_entry : section_table_entry->relocations)
            {
                if (relocation_entry->symbol == label)
                {
                    relocation_entry->type   = R_LOC;
                    relocation_entry->symbol = symbol_table[label]->in_section;
                    relocation_entry->addend = symbol_table[label]->value;
                }
            }
        }

        // And check in the current section, because it is still not added
        // in "section_table".
        for (auto& relocation_entry : curr_section->relocations)
        {
            if (relocation_entry->symbol == label)
            {
                relocation_entry->type   = R_LOC;
                relocation_entry->symbol = symbol_table[label]->in_section;
                relocation_entry->addend = symbol_table[label]->value;
            }
        }


        // TODO: small__backpatching(); // GiveYouUp

        /*
            If it's a LOCal symbol from the same section as the patch,
            then remove it from symbol_pool and perform small_backpatching.
        */

        // if ( ! symbol_table[label]->global && (
        //                                         (symbol_table[label]->flink_head == nullptr) // Doesn't have patches

        //                                         ||

        //                                         (
        //                                          symbol_table[label]->flink_head
        //                                             &&
        //                                          symbol_table[label]->flink_head->in_section == curr_section->name
        //                                         )
        //                                       )
        //    )
        // {
        //     remove_from_symbol_pool(label);

        //     /* Perform small backpatching */
        //     small_backpatching(symbol_table[label]->flink_head, // flink
        //                        symbol_table[label]->value);     // value

        // }
    }
    else
    {
        /* Create an Entry in Symbol_Table */
        symbol_table[label] = new Symbol_Table_Entry(location_counter,    // value
                                                     curr_section->name,  // in_section
                                                     false,               // global
                                                     true);               // defined
    }
}


// ----------------------------------------------------------------------------


/* ***************************************** */
/* * Directives (Most do NOT produce data) * */
/* ***************************************** */

/*
    OKAY:
        .global symb
        .global symb

    NOT OKAY:
        .global symb2
        .extern symb2

    NOT OKAY:
        .extern symb3
        .global symb3

    NOT OKAY:
        .extern symb4
        .extern symb4

*/

void Assembler::directive_global(std::vector<std::string> vec_symbols)
{
    /* --printing-- */
    // for (int i = 0; i < vec_symbols.size(); i++)
    //     std::cout << "\n\t" << "directive_global: " << vec_symbols[i];
    // std::cout << "\n";



    // "vec_symbols" is from parser.hpp
    for (const string& symbol : vec_symbols)
    {
        if (exists_in_symbol_table(symbol))
        {
            if (symbol_table[symbol]->in_section == EXTERNAL_SECTION)
            {
                cout << "\n\t========================"
                     << "\n\t=== Assembler ERROR: === Symbol: \"" << symbol << "\""
                     << "\n\t========================"
                     << "\n\tSymbol \""
                     << symbol
                     << "\" cannot be used in both \".extern\" and \".global\" "
                     << "at the same time!"
                     << "\n\t"
                     << "(i.e. Symbol \""
                     << symbol
                     << "\" cannot be both Imported and Exported at the "
                     << "same time, respectively)"
                     << "\n\n";

                exit(-1);
            }
            else
            {
                /* Symbol CAN INDEED be declared .global multiple times */
                /* (i.e. Symbol CAN INDEED be Exported multiple times   */
                symbol_table[symbol]->global = true;


            

                /*
                    If if gets .global simb after the "simb" gets defined.
                    The we MUST return the Relocation back to R_GLOB_UND
                */

                // for (auto& name_and_entry : section_table)
                // {
                //     Section_Table_Entry* section_table_entry = name_and_entry.second;

                //     for (auto& relocation_entry : section_table_entry->relocations)
                //     {
                //         if (relocation_entry->symbol == label)
                //         {
                //             relocation_entry->type   = R_GLOB_UND
                //             relocation_entry->symbol = symbol;
                //             relocation_entry->addend = 0;
                //         }
                //     }
                // }

                // // And check in the current section, because it is still not added
                // // in "section_table".
                // for (auto& relocation_entry : curr_section->relocations)
                // {
                //     if (relocation_entry->symbol == label)
                //     {
                //         relocation_entry->type   = R_LOC;
                //         relocation_entry->symbol = symbol_table[label]->in_section;
                //         relocation_entry->addend = symbol_table[label]->value;
                //     }
                // }



            }
        }
        else
        {
            symbol_table[symbol] = new Symbol_Table_Entry(true,   // global
                                                          false); // defined
        }
    }
}


void Assembler::directive_extern(std::vector<std::string> vec_symbols)
{
    /* --printing-- */
    // for (int i = 0; i < vec_symbols.size(); i++)
    //     std::cout << "\n\t" << "directive_extern: " << vec_symbols[i];
    // std::cout << "\n";


    // "vec_symbols" is from parser.hpp
    for (const string& symbol : vec_symbols)
    {
        /* You CANNOT declare a Symbol .extern more than once.                    */
        /* You CANNOT use the same Symbol in both .extern and .global directives  */
        /* (i.e. You CANNOT both Import and Export the same Symbol, respectively) */
        /* You CANNOT declare a Symbol .extern if it is used locally before the   */
        /* declaration                                                            */

        if (exists_in_symbol_table(symbol))
        {
            cout << "\n\t========================"
                 << "\n\t=== Assembler ERROR: === Symbol: \"" << symbol << "\""
                 << "\n\t========================"
                 << "\n\t\t"
                 << "1. You can't declare the symbol \".extern\" more than once!"
                 << "\n\t\t\tAND"
                 << "\n\t\t"
                 << "2. You can't declare the symbol both \".extern\" and \".global\" "
                 << "at the same time!"
                 << "\n\t\t\tAND"
                 << "\n\t\t"
                 << "3. You can't declare the symbol \".extern\" if it is used locally "
                 << "before the \".extern\" declaration."
                 << "\n\n";
            exit(-1);
        }

        symbol_table[symbol] = new Symbol_Table_Entry(0,                 // value(offset)
                                                      EXTERNAL_SECTION,  // in_section
                                                      true,              // global
                                                      false);            // defined
    }
}


// TODO: Explanation in detail
void Assembler::directive_section(std::string str_name) // Not quite done
{
    /* --printing-- */
    // std::cout << "\n\t" << "directive_section: " << str_name << "\n";

    if (curr_section) // If curr_section is not nullptr
    {
        /* Proclaim this section's length and resize the data just in case */
        curr_section->length = location_counter;
        curr_section->data.resize(curr_section->length);

        /* Create literal and symbol_literal pools */
        curr_section->assign_offsets_to_literals();
        curr_section->assign_offsets_to_symbol_literals();

        /* Embed literals from literal pool immediately */
        curr_section->embed_all_literals_at_the_end_of_the_section();

        /*** SMALL BACKPATCHING ***/

        // Small backpatching even for standard literals, because we
        // do NOT know the offset until the section is closed.
        for (const auto& entry : curr_section->literal_pool)
        {
            const uint32_t& literal                           = entry.first;
            const uint32_t& offset_to_literal_in_literal_pool = entry.second;
            
            small_backpatching(umap_literals_FRTList[literal],
                               offset_to_literal_in_literal_pool);
        }

        // Small backpatching for offsets to symbol_literals, because we
        // do NOT know the offest untli the section is closed
        for (const auto& entry : curr_section->symbol_pool)
        {
            const string&   symbol_name       = entry.first;
            const uint32_t& offset_in_section = entry.second;

            small_backpatching(symbol_table[symbol_name]->flink_head, offset_in_section);
        }

        /* Create Relocation Table Entries for "symbol literals" */
        make_relocations_for_symbol_literals();


        /* Don't push it in "sections_in_order" if there already was such section */
        if ( ! section_table[curr_section->name])
            sections_in_order.push_back(curr_section->name);


        /* Push current section to section_table */
        section_table[curr_section->name] = curr_section;


        /* --printing-- */
        // print_relocations();
        // print_data();
    }

    curr_section = new Section_Table_Entry(str_name);

    location_counter = 0; // Reset location_counter
}



void Assembler::directive_word(std::string str_symbol) // Done
{
    /* --printing-- */
    // std::cout << "\n\t" << "directive_word_symbol: " << str_symbol << "\n";

    if (! exists_in_symbol_table(str_symbol))
    {
        symbol_table[str_symbol] = new Symbol_Table_Entry(false,  // global
                                                          false); // defined
    }

    check_section();
    curr_section->embed_literal(0x00000000);

    // Once the label gets defined, change every Relocation_entry with
    // that symbol from R_GLOBAL_UND to R_LOC and change symbol to the
    // name of the current section(the one it is defined in)
    // This will happen in Assembler::label(...)

    make_relocation_entry(str_symbol, location_counter);

    location_counter += ONE_INSTRUCTION_SIZE;
}


void Assembler::directive_word_lit(uint32_t literal)
{
    /* --printing-- */
    // std::cout << "\n\t" << "directive_word_literal: " << literal << "\n";

    check_section(); // curr_section must NOT be nullptr
    curr_section->embed_literal(literal);

    location_counter += ONE_INSTRUCTION_SIZE;
}

void Assembler::directive_skip(int bytes)
{
    /* --printing-- */
    // std::cout << "\n\t" << "directive_skip: " << bytes << " bytes\n";

    for (int i = 0; i < bytes; i++)
        curr_section->data.push_back(0x00); // Each iteration push one Byte

    location_counter += bytes;
}


void Assembler::Assembler::directive_end ()
{
    /* --printing-- */
    // std::cout << "\n\t" << "directive_end\n";

    if (curr_section)
    {
        /* Proclaim this section's length and resize the data just in case */
        curr_section->length = location_counter;
        curr_section->data.resize(curr_section->length);

        /* Create literal and symbol_literal pools */
        curr_section->assign_offsets_to_literals();
        curr_section->assign_offsets_to_symbol_literals();

        /* Embed literals from literal pool immediately */
        curr_section->embed_all_literals_at_the_end_of_the_section();

        /*** SMALL BACKPATCHING ***/

        // Small backpatching even for standard literals, because we
        // do NOT know the offset until the section is closed.
        for (const auto& entry : curr_section->literal_pool)
        {
            const uint32_t& literal                           = entry.first;
            const uint32_t& offset_to_literal_in_literal_pool = entry.second;
            
            small_backpatching(umap_literals_FRTList[literal],
                               offset_to_literal_in_literal_pool);
        }

        // Small backpatching for offsets to symbol_literals, because we
        // do NOT know the offest untli the section is closed
        for (const auto& entry : curr_section->symbol_pool)
        {
            const string&   symbol_name       = entry.first;
            const uint32_t& offset_in_section = entry.second;

            small_backpatching(symbol_table[symbol_name]->flink_head, offset_in_section);
        }

        /* Create Relocation Table Entries for "symbol literals" */
        make_relocations_for_symbol_literals();


        /* Don't push it in "sections_in_order" if there already was such section */
        if ( ! section_table[curr_section->name])
            sections_in_order.push_back(curr_section->name);


        /* Push current section to section_table */
        section_table[curr_section->name] = curr_section;

        /* --printing-- */
        // print_relocations();
        // print_data();
    }


    // We do it this way because Relocation entries may be changed once some
    // label gets defined in the same module afterwards and it's a LOCal symbol
    // Therefore, we can't embed relocation_table once the section is closed,
    // because it may be changed until we hit that ".end" directive.

    curr_section = nullptr;
    location_counter = 0;

    final_backpatching();



    // Append all section(in the order of processing) and its relocation tables
    for (const std::string& section_name : sections_in_order)
    {
        append_section_table_info_and_its_relocations_to_object_file
            (section_table[section_name]);
    }

    // Append ENTIRE symbol_table
    append_symbol_table_info_to_object_file(symbol_table);

    /* --printing-- */
    // print_symbol_table();
}

// ----------------------------------------------------------------------------

/* *****************************/
/* Instructions (Produce data) */
/* *****************************/


void Assembler::instr_halt()
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_HALT\n";

    /*

                              **Usage**

                                halt


          **General**                               **Literal**

            halt                               |   Stops executing instructions



            I            II            III           IV
        0000 0000  |  0000 0000  |  0000 0000  |  0000 0000
    */

    curr_section->embed_bytes({0x00, 0x00, 0x00, 0x00}); // 00 00 00 00 - halt

    location_counter += ONE_INSTRUCTION_SIZE;
}


void Assembler::instr_int()
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_INT\n";

    /*

                              **Usage**

                                int


          **General**                               **Literal**

            int                                |   It causes interrupt on CPU


            I            II            III           IV
        0001 0000  |  0000 0000  |  0000 0000  |  0000 0000
    */

    curr_section->embed_bytes({0x01, 0x00, 0x00, 0x00}); // 01 00 00 00 - int

    location_counter += ONE_INSTRUCTION_SIZE;
}


void Assembler::instr_iret()
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_IRET\n";

    /*
        iret instruction doesn't have one 32-bit instruction code, instead it
        uses two instructions:

            1. pop pc
            2. pop status


        In the paper it is under "ld" opcode, however, for example:

            0x93 is literally a "pop" instruction.

            0x97 is also a "pop" instruction, but it pops to one of the
            "special" registers, which are one of the program-available
            registers:

                        CSR<idx>

                1. status  (index 0 in CSR)
                2. handler (index 1 in CSR)
                3. cause   (index 2 in CSR)



                ld
                 |
                 v  I            II            III           IV
                1001 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD


            1) "pop" to one of the 16 GRPs(from 0 to 15), specified by BBBB.

               BBBB is 4 bits, which means that it can indeed represent all 16
               indices.

               gpr15 <==> r15 <==> pc

               ld = 9
                  MMMM == 3
               ld MMMM==0b0011: gpr[A]<=mem32[gpr[B]]; gpr[B]<=gpr[B]+D;




            2) "pop" to one of the special registers, i.e. BBBB can be either:
                    0, 1, or 2.

                ld = 9
                    MMMM == 7
                ld  MMMM == 0b0111: csr[A]<=mem32[gpr[B]]; gpr[B]<=gpr[B]+D;
    */


    /* Pop to either: "status", "handler" or "cause" register */
    uint8_t op_code = 0x9;
    uint8_t mode    = 0x7;

    uint8_t status_idx = 0x00; // status = 0, handler = 1, cause = 2

    // SP_IDX is a constant 14, represents index in GPRs, r14 is a "sp" register
    uint8_t first_byte  = ((op_code    << 4) & 0xF0) | (mode   & 0x0F);
    uint8_t second_byte = ((status_idx << 4) & 0xF0) | (SP_IDX & 0x0F);
    uint8_t third_byte  = UNUSED; // 0x00
    uint8_t fourth_byte = ONE_INSTRUCTION_SIZE; // size that we have to increase sp by. It's 0x04

    curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

    location_counter += ONE_INSTRUCTION_SIZE;

    // PC_IDX is a constant 15, represents index in GPRs, r15 is a "pc" register
    instr_pop(PC_IDX); // TODO? Prob implicit. += ONE_INSTRUCTION_SIZE or 2*ONE
}


void Assembler::instr_call(Operand operand)
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_CALL: ";

    switch (operand.addr_mode)
    {
        case MEM_LIT:


            /* --printing-- */
            // printf("\tMEM_LIT : %2x", operand.literal);

            if (fits_in_12_bits(operand.literal))
            {
                /*
                                      **Usage**

                                    call 0xABC
                                         ~~~~~
                                           ^
                                    _______|
                                    |
                  **General**       |                       **Literal**
                                    |
                call operand --------                      | push pc; pc <= operand;




                    call
                     |
                     |
                     v  I            II            III           IV
                    0010 MMMM  |  AAAA BBBB  |  0000 DDDD  |  DDDD DDDD

                    MMMM==0b0000: push pc; pc<=gpr[A]+gpr[B]+D;

                */
                uint8_t op_code = 0x02;
                uint8_t mode    = 0x00;

                uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode & 0x0F);
                uint8_t second_byte = UNUSED; // 0x00
                uint8_t third_byte  = ((UNUSED  << 4) & 0xF0) | (operand.literal >> 8) & 0x0F;
                uint8_t fourth_byte = operand.literal & 0xFF;

                curr_section->embed_bytes
                        ({first_byte, second_byte, third_byte, fourth_byte});
            }
            else
            {
                if ( ! curr_section->exists_in_literal_pool(operand.literal))
                    curr_section->literal_pool.insert( {operand.literal, -1} );

                /*

                                      **Usage**

                                    call 0xAABBCCDD
                                         ~~~~~~~~~~
                                             ^
                                             |
                                _____________|
                                |
                            0xAABBCCDD cannot fit in 4B alongside op_code and
                            mode, therefore it will be in the literal_pool of
                            this section, immediately after the entire content
                            of this current section.

                            It will become this: (%r15 is pc)
                            (0xDDD is an offset from current PC to value that
                            is stored immediately at the end of the section)

                                   call [%r15 + 0xDDD]
                                        ~~~~~~~~~~~~~
                                             ^
                                    _________|
                                    |
                  **General**       |                       **Literal**
                                    |
                call operand --------                      | push pc; pc <= operand;



                    call
                     |
                     |
                     v  I            II            III           IV
                    0010 MMMM  |  AAAA BBBB  |  0000 DDDD  |  DDDD DDDD

                    MMMM==0b0001: push pc; pc<=mem32[gpr[A]+gpr[B]+D];

                */
                int offset;


                if (curr_section->literal_pool[operand.literal] == EMPTY)
                {
                    /*
                       XX XX XX XX ... 21 F0 0? ??
                                       0  1  2  3
                                       ^
                                       |
                          _____________|
                          |
                        location_counter points here at the moment

                        This doesn't literally mean offset 0 from the beginning
                        of this section, it means whichever address
                        location_counter points to, it's the 0th byte, 1st
                        byte, 2nd byte and 3rd byte from that address.

                        Therefore, since we want to patch from the 2nd byte, we
                        must say:

                            location_counter + 2

                       XX XX XX XX ... 21 F0 0? ??
                                       0  1  2  3
                                             ^
                                             |
                                       ______|
                                       |
                        which is "patch_address" in Forward_Reference_Table.

                    */

                    offset = 0; // 0x0000

                    // TODO: #define OFFSET_TO_LITERAL_PART_OF_INSTRUCTION 2

                    // TODO: 2 = OFFSET_TO_LITERAL_PART_OF_INSTRUCTION
                    // TODO: 4 = ONE_INSTRUCTION_SIZE

                    // Make FRT and put new_flink at the head of the list
                    Forward_Reference_Table* new_flink = new Forward_Reference_Table(location_counter + 2, // patch_address
                                                                                     -location_counter-4,  // FRT_addend
                                                                                     curr_section->name);  // in_section


                    // If it doesn't exist, create [literal, nullptr] entry
                    if (
                        umap_literals_FRTList.find(operand.literal)
                        == 
                        umap_literals_FRTList.end()
                       )
                    {
                        umap_literals_FRTList.insert( {operand.literal, nullptr} );
                    }

                    // Becomes "head" of the FRTList for that literal
                    new_flink->next = umap_literals_FRTList[operand.literal];
                    umap_literals_FRTList[operand.literal] = new_flink;
                }
                else
                {
                    offset = curr_section->literal_pool[operand.literal] - location_counter - 4;
                }

                uint8_t op_code = 0x02;
                uint8_t mode    = 0x01;

                uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode   & 0x0F);
                uint8_t second_byte = ((PC_IDX  << 4) & 0xF0) | (UNUSED & 0x0F);
                uint8_t third_byte  = ((UNUSED  << 4) & 0xF0) | ((offset >> 8) & 0x0F);
                uint8_t fourth_byte = offset & 0xFF;

                curr_section->embed_bytes
                        ({first_byte, second_byte, third_byte, fourth_byte});
            }

            location_counter += ONE_INSTRUCTION_SIZE; // 4

            break;


        case MEM_SYM:

            /* New Symbol in symbol_table */
            if ( ! exists_in_symbol_table(operand.symbol))
            {
                symbol_table[operand.symbol] = new Symbol_Table_Entry(false,  // global
                                                                      false); // defined
            }

            /* New Symbol in symbol_pool  */
            if ( ! curr_section->exists_in_symbol_pool(operand.symbol) && 
                 ! symbol_table[operand.symbol]->defined) // If it's defined don't create
            {
                curr_section->symbol_pool.insert( {operand.symbol, -1} );
            }

            /*
                                    call my_label
                                         ~~~~~~~
                                           ^
                                ___________|
                                |
                            my_label's value will be at the symbol_pool, after
                            the entire content of this current section and
                            after the literal_pool.

                            It will become this: (%r15 is pc)
                            (0xDDD is an offset from current PC to value that
                            is stored at the end of the section, after the
                            literal_pool)

                                   call [%r15 + 0xDDD]
                                        ~~~~~~~~~~~~~
                                             ^
                                    _________|
                                    |
                  **General**       |                       **Literal**
                                    |
                call operand --------                  | push pc; pc <= operand;




                call
                 |
                 |
                 v  I            II            III           IV
                0010 MMMM  |  AAAA BBBB  |  0000 DDDD  |  DDDD DDDD

                MMMM==0b0001: push pc; pc<=mem32[gpr[A]+gpr[B]+D];

            */

            /* --printing-- */
            // std::cout << "\tMEM_SYM\n";


            int offset;

            if (symbol_table[operand.symbol]->defined &&
                symbol_table[operand.symbol]->in_section == curr_section->name)
            {
                // -4 because at the time of executing this instruction, the
                // PC points to a NEXT instruction, therefore we have t
                // subtract 4 which is ONE_INSTRUCTION_SIZE
                offset = symbol_table[operand.symbol]->value - location_counter - 4;


                    /*

                        If the symbol is defined in the same section, then
                        it essentially becomes just this:

                                          **Usage**

                                        call 0xABC
                                             ~~~~~
                                               ^
                                        _______|
                                        |
                      **General**       |                       **Literal**
                                        |
                    call operand --------                      | push pc; pc <= operand;

                    here, instead of operand, we'll
                    just use "offset".


                        call
                         |
                         |
                         v  I            II            III           IV
                        0010 MMMM  |  AAAA BBBB  |  0000 DDDD  |  DDDD DDDD

                        MMMM==0b0000: push pc; pc<=gpr[A]+gpr[B]+D;

                    */
                uint8_t op_code = 0x02;
                uint8_t mode    = 0x00;

                uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode & 0x0F);
                uint8_t second_byte = ((PC_IDX  << 4) & 0xF0) | (UNUSED & 0x0F);
                uint8_t third_byte  = ((UNUSED  << 4) & 0xF0) | (offset >> 8) & 0x0F;
                uint8_t fourth_byte = offset & 0xFF;

                curr_section->embed_bytes
                        ({first_byte, second_byte, third_byte, fourth_byte});

                location_counter += ONE_INSTRUCTION_SIZE; // 4

                break;
            }
            else if (curr_section->symbol_pool[operand.symbol] == EMPTY || 
                     symbol_table[operand.symbol]->defined) // But in some previous section
            {
                /* New Symbol in symbol_pool  */
                if ( ! curr_section->exists_in_symbol_pool(operand.symbol))
                {
                    curr_section->symbol_pool.insert( {operand.symbol, EMPTY} );
                }

                /*
                   XX XX XX XX ... 21 F0 0? ??
                                   0  1  2  3
                                   ^
                                   |
                      _____________|
                      |
                    location_counter points here at the moment

                    This doesn't literally mean offset 0 from the beginning of
                    this section, it means whichever address location_counter
                    points to, it's the 0th byte, 1st byte, 2nd byte and 3rd
                    byte from that address.

                    Therefore, since we want to patch from the 2nd byte, we
                    must say:

                        location_counter + 2

                   XX XX XX XX ... 21 F0 0? ??
                                   0  1  2  3
                                         ^
                                         |
                                   ______|
                                   |
                    which is "patch_address" in Forward_Reference_Table.

                */

                offset = 0; // 0x0000

                // Make FRT and put new_flink at the head of the list
                Forward_Reference_Table* new_flink =
                        new Forward_Reference_Table(location_counter + 2, // patch_address
                                                    -location_counter-4,  // FRT_addend
                                                    curr_section->name);  // in_section

                new_flink->next = symbol_table[operand.symbol]->flink_head;
                symbol_table[operand.symbol]->flink_head = new_flink;

            }
            else
                offset = curr_section->symbol_pool[operand.symbol] - location_counter - 4;

            uint8_t op_code = 0x02;
            uint8_t mode    = 0x01;

            uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode   & 0x0F);
            uint8_t second_byte = ((PC_IDX  << 4) & 0xF0) | (UNUSED & 0x0F);
            uint8_t third_byte  = ((UNUSED  << 4) & 0xF0) | ((offset >> 8) & 0x0F);
            uint8_t fourth_byte = offset & 0xFF;

            curr_section->embed_bytes
                    ({first_byte, second_byte, third_byte, fourth_byte});

            location_counter += ONE_INSTRUCTION_SIZE; // 4

            break;
    }
}


void Assembler::instr_ret()
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_RET\n";

    /*

                              **Usage**

                                ret


          **General**                               **Literal**

            ret                                |      pop pc;

    */

    // "ret" instruction is literally just "pop %pc" instruction
    instr_pop(PC_IDX);
}


void Assembler::instr_jmp(Operand operand)
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_JMP: ";

    switch (operand.addr_mode)
    {
        case MEM_LIT:

            /* --printing-- */
            // printf("(Mode: MEM_LIT, literal = 0x%x)", operand.literal);

            if (fits_in_12_bits(operand.literal))
            {
                /*

                                      **Usage**

                                    jmp 0xABC
                                        ~~~~~
                                          ^
                                    ______|
                                    |
                  **General**       |                       **Literal**
                                    |
                jmp operand ---------                     | pc <= operand;



                   jmp
                   |
                   |
                   v  I            II            III           IV
                   0011 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                   MMMM==0b0000: pc<=gpr[A]+D;
                */

                uint8_t op_code = 0x03;
                uint8_t mode    = 0x00;

                uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode   & 0x0F);
                uint8_t second_byte = UNUSED; // 0x00
                uint8_t third_byte  = ((UNUSED  << 4) & 0xF0) | (operand.literal >> 8) & 0x0F;
                uint8_t fourth_byte = operand.literal & 0xFF;

                curr_section->embed_bytes
                    ({first_byte, second_byte, third_byte, fourth_byte});
            }
            else
            {
                if ( ! curr_section->exists_in_literal_pool(operand.literal))
                    curr_section->literal_pool.insert( {operand.literal, -1} );


                /*
                                      **Usage**

                                    jmp 0xAABBCCDD
                                        ~~~~~~~~~~
                                             ^
                                             |
                                _____________|
                                |
                            0xAABBCCDD cannot fit in 4B alongside op_code and
                            mode, therefore it will be in the literal_pool of
                            this section, immediately after the entire content
                            of this current section.

                            It will become this: (%r15 is pc)
                            (0xDDD is an offset from current PC to value that
                            is stored immediately at the end of the section)

                                   jmp [%r15 + 0xDDD]
                                       ~~~~~~~~~~~~~~
                                             ^
                                    _________|
                                    |
                  **General**       |                       **Literal**
                                    |
                jmp operand ---------                     | pc <= operand;


                   jmp
                   |
                   |
                   v  I            II            III           IV
                   0011 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                   MMMM==0b1000: pc<=mem32[gpr[A]+D];
                */
                int offset;

                if (curr_section->literal_pool[operand.literal] == EMPTY)
                {
                    /*
                       XX XX XX XX ... 38 F0 0? ??
                                       0  1  2  3
                                       ^
                                       |
                          _____________|
                          |
                        location_counter points here at the moment

                        This doesn't literally mean offset 0 from the beginning
                        of this section, it means whichever address
                        location_counter points to, it's the 0th byte, 1st
                        byte, 2nd byte and 3rd byte from that address.

                        Therefore, since we want to patch from the 2nd byte, we
                        must say:

                            location_counter + 2

                       XX XX XX XX ... 38 F0 0? ??
                                       0  1  2  3
                                             ^
                                             |
                                       ______|
                                       |
                        which is "patch_address" in Forward_Reference_Table.

                    */

                    offset = 0; // 0x0000

                    // Make FRT and put new_flink at the head of the list
                    Forward_Reference_Table* new_flink =
                            new Forward_Reference_Table(location_counter + 2, // patch_address
                                                        -location_counter-4,  // FRT_addend
                                                        curr_section->name);  // in_section

                    // If it doesn't exist, create [literal, nullptr] entry
                    if (
                        umap_literals_FRTList.find(operand.literal)
                        == 
                        umap_literals_FRTList.end()
                       )
                    {
                        umap_literals_FRTList.insert( {operand.literal, nullptr} );
                    }

                    // Becomes "head" of the FRTList for that literal
                    new_flink->next = umap_literals_FRTList[operand.literal];
                    umap_literals_FRTList[operand.literal] = new_flink;
                }
                else
                {
                    offset = curr_section->literal_pool[operand.literal] - location_counter - 4;
                }

                uint8_t op_code = 0x03;
                uint8_t mode    = 0x08;

                uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode   & 0x0F);
                uint8_t second_byte = ((PC_IDX  << 4) & 0xF0) | (UNUSED & 0x0F);
                uint8_t third_byte  = ((UNUSED  << 4) & 0xF0) | ((offset >> 8) & 0x0F);
                uint8_t fourth_byte = offset & 0xFF;

                curr_section->embed_bytes
                    ({first_byte, second_byte, third_byte, fourth_byte});

            }

            location_counter += ONE_INSTRUCTION_SIZE; // 4

            break;

        case MEM_SYM:
            // printf("(Mode: MEM_SYM, symbol = %s)", operand.symbol);

            /* --printing-- */
            // std::cout << "(Mode: MEM_SYM, symbol " << operand.symbol << ")";


            /* New Symbol in symbol_table */
            if ( ! exists_in_symbol_table(operand.symbol))
            {
                symbol_table[operand.symbol] = new Symbol_Table_Entry(false,  // global
                                                                      false); // defined
            }

            /* New Symbol in symbol_pool  */
            if ( ! curr_section->exists_in_symbol_pool(operand.symbol) && 
                 ! symbol_table[operand.symbol]->defined) // If it's defined don't create
            {
                curr_section->symbol_pool.insert( {operand.symbol, -1} );
            }

            /*
                                      **Usage**

                                    jmp my_label
                                        ~~~~~~~~
                                          ^
                                __________|
                                |
                            my_label's value will be at the symbol_pool, after
                            the entire content of this current section and
                            after the literal_pool.

                            It will become this: (%r15 is pc)
                            (0xDDD is an offset from current PC to value that
                            is stored at the end of the section, after the
                            literal_pool)

                                   jmp [%r15 + 0xDDD]
                                       ~~~~~~~~~~~~~~
                                             ^
                                    _________|
                                    |
                  **General**       |                       **Literal**
                                    |
                jmp operand ---------                     | pc <= operand;


               jmp
               |
               |
               v  I            II            III           IV
               0011 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

               MMMM==0b1000: pc<=mem32[gpr[A]+D];
            */
            int offset;

            if (symbol_table[operand.symbol]->defined &&
                symbol_table[operand.symbol]->in_section == curr_section->name)
            {
                offset = symbol_table[operand.symbol]->value - location_counter - 4;


                  /*
                    If it's some local symbol that is defined in the same
                    section, then we can just jump to to pc+offset directly.


                                        jmp 0xABC
                                            ~~~~~
                                              ^
                                        ______|
                                        |
                      **General**       |                       **Literal**
                                        |
                    jmp operand ---------                     | pc <= operand;

                    instead of "operand" we have offset,
                    but we also have a AAAA, which is 15,
                    i.e. a PC register.



                       jmp
                       |
                       |
                       v  I            II            III           IV
                       0011 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                       MMMM==0b0000: pc<=gpr[A]+D;
                    */

                uint8_t op_code = 0x03;
                uint8_t mode    = 0x00;

                uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode   & 0x0F);
                uint8_t second_byte = ((PC_IDX  << 4) & 0xF0) | (UNUSED & 0x0F);
                uint8_t third_byte  = ((UNUSED  << 4) & 0xF0) | (offset >> 8) & 0x0F;
                uint8_t fourth_byte = offset & 0xFF;

                curr_section->embed_bytes
                    ({first_byte, second_byte, third_byte, fourth_byte});

                location_counter += ONE_INSTRUCTION_SIZE; // 4

                break;
            }
            else if (curr_section->symbol_pool[operand.symbol] == EMPTY || 
                     symbol_table[operand.symbol]->defined) // But in some previous section
            {
                /* New Symbol in symbol_pool  */
                if ( ! curr_section->exists_in_symbol_pool(operand.symbol))
                {
                    curr_section->symbol_pool.insert( {operand.symbol, EMPTY} );
                }

                /*
                   XX XX XX XX ... 38 F0 0? ??
                                   0  1  2  3
                                   ^
                                   |
                      _____________|
                      |
                    location_counter points here at the moment

                    This doesn't literally mean offset 0 from the beginning of
                    this section, it means whichever address location_counter
                    points to, it's the 0th byte, 1st byte, 2nd byte and 3rd
                    byte from that address.

                    Therefore, since we want to patch from the 2nd byte, we
                    must say:

                        location_counter + 2

                   XX XX XX XX ... 38 F0 0? ??
                                   0  1  2  3
                                         ^
                                         |
                                   ______|
                                   |
                    which is "patch_address" in Forward_Reference_Table.

                */


                offset = 0; // 0x0000

                // Make FRT and put new_flink at the head of the list
                Forward_Reference_Table* new_flink =
                        new Forward_Reference_Table(location_counter + 2, // patch_address
                                                    -location_counter-4,  // FRT_addend
                                                    curr_section->name);  // in_section
                                                    // nullptr, 
                                                    // 0,     // jump_like
                                                    // 0x30); // code

                new_flink->next = symbol_table[operand.symbol]->flink_head;
                symbol_table[operand.symbol]->flink_head = new_flink;
            }
            else
            {
                offset = curr_section->symbol_pool[operand.symbol] - location_counter - 4;
            }


            uint8_t op_code = 0x03;
            uint8_t mode    = 0x08;

            /*                          HIGHER 4 bits         LOWER 4 bits  */
            uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode   & 0x0F);
            uint8_t second_byte = ((PC_IDX  << 4) & 0xF0) | (UNUSED & 0x0F);
            uint8_t third_byte  = ((UNUSED  << 4) & 0xF0) | ((offset >> 8) & 0x0F);
            uint8_t fourth_byte = offset & 0xFF;

            curr_section->embed_bytes
                ({first_byte, second_byte, third_byte, fourth_byte});

            location_counter += ONE_INSTRUCTION_SIZE; // 4

            break;
    }
}


void Assembler::instr_beq(uint32_t reg_1, uint32_t reg_2, Operand operand)
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_BEQ\n";

    switch (operand.addr_mode)
    {
        case MEM_LIT:

            /* --printing-- */
            // printf("(Mode: MEM_LIT, literal = 0x%x)", operand.literal);

            if (fits_in_12_bits(operand.literal))
            {
                /*
                                      **Usage**

                                    beq %r1, %r2, 0xABC
                                                  ~~~~~
                                                    ^
                                    ________________|
                                    |
                  **General**       |                       **Literal**
                                    |
                beq %gpr1, %gpr2, operand                  | if (gpr1 == gpr2) pc <= operand;



                     beq, because of the mode = 0x01
                     |
                     |
                     v  I            II            III           IV
                    0011 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                    MMMM==0b0001: if (gpr[B] == gpr[C]) pc<=gpr[A]+D;
                */

                uint8_t op_code = 0x03;
                uint8_t mode    = 0x01;

                uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode  & 0x0F);
                uint8_t second_byte = ((UNUSED  << 4) & 0xF0) | (reg_1 & 0x0F);
                uint8_t third_byte  = ((reg_2   << 4) & 0xF0) | (operand.literal >> 8) &0x0F;
                uint8_t fourth_byte  = operand.literal & 0xFF;

                curr_section->embed_bytes
                    ({first_byte, second_byte, third_byte, fourth_byte});
            }
            else
            {

                if ( ! curr_section->exists_in_literal_pool(operand.literal))
                    curr_section->literal_pool.insert( {operand.literal, -1} );

                /*

                                      **Usage**

                                    beq %r1, %r2, 0xAABBCCDD
                                                  ~~~~~~~~~~~
                                                       ^
                                                       |
                                _______________________|
                                |
                            0xAABBCCDD cannot fit in 4B alongside op_code and
                            mode, therefore it will be in the literal_pool of
                            this section, immediately after the entire content
                            of this current section.

                            It will become this: (%r15 is pc)
                            (0xDDD is an offset from current PC to value that
                            is stored immediately at the end of the section)

                                   beq %r1, %r2, [%r15 + 0xDDD]
                                                 ~~~~~~~~~~~~~~
                                                       ^
                                    ___________________|
                                    |
                  **General**       |                       **Literal**
                                    |
                beq %gpr1, %gpr2, operand                  | if (gpr1 == gpr2) pc <= operand;




                     beq, because of the mode = 0x09
                     |
                     |
                     v  I            II            III           IV
                    0011 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                    MMMM==0b1001: if (gpr[B] == gpr[C]) pc<=mem32[gpr[A]+D];
                */
                int offset;

                if (curr_section->literal_pool[operand.literal] == EMPTY)
                {
                    /*
                               index reg_1     index reg_2
                                       |____ _____|
                                           | |
                                           V v
                       XX XX XX XX ... 39 FR R? ??
                                       0  1  2  3
                                       ^
                                       |
                          _____________|
                          |
                        location_counter points here at the moment

                        This doesn't literally mean offset 0 from the beginning
                        of this section, it means whichever address
                        location_counter points to, it's the 0th byte, 1st
                        byte, 2nd byte and 3rd byte from that address.

                        Therefore, since we want to patch from the 2nd byte, we
                        must say:

                            location_counter + 2


                               index reg_1     index reg_2
                                       |____ _____|
                                           | |
                                           V v
                       XX XX XX XX ... 39 FR R? ??
                                       0  1  2  3
                                             ^
                                             |
                                       ______|
                                       |
                        which is "patch_address" in Forward_Reference_Table.

                    */

                    offset = 0; // 0x0000

                    // Make FRT and put new_flink at the head of the list
                    Forward_Reference_Table* new_flink =
                            new Forward_Reference_Table(location_counter + 2, // patch_address
                                                        -location_counter-4,  // FRT_addend
                                                        curr_section->name);  // in_section

                    // If it doesn't exist, create [literal, nullptr] entry
                    if (
                        umap_literals_FRTList.find(operand.literal)
                        == 
                        umap_literals_FRTList.end()
                       )
                    {
                        umap_literals_FRTList.insert( {operand.literal, nullptr} );
                    }

                    // Becomes "head" of the FRTList for that literal
                    new_flink->next = umap_literals_FRTList[operand.literal];
                    umap_literals_FRTList[operand.literal] = new_flink;
                }
                else
                {
                    offset = curr_section->literal_pool[operand.literal] - location_counter - 4;
                }

                uint8_t op_code = 0x03;
                uint8_t mode    = 0x09;

                uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode  & 0x0F);
                uint8_t second_byte = ((PC_IDX  << 4) & 0xF0) | (reg_1 & 0x0F);
                uint8_t third_byte  = ((reg_2   << 4) & 0xF0) | ((offset >> 8) & 0x0F);
                uint8_t fourth_byte = offset & 0xFF;

                curr_section->embed_bytes
                    ({first_byte, second_byte, third_byte, fourth_byte});
            }


            location_counter += ONE_INSTRUCTION_SIZE; // 4

            break;

        case MEM_SYM:
            // printf("(Mode: MEM_SYM, symbol = %s)", operand.symbol);

            /* --printing-- */
            // std::cout << "(Mode: MEM_SYM, symbol " << operand.symbol << ")";


            /* New Symbol in symbol_table */
            if ( ! exists_in_symbol_table(operand.symbol))
            {
                symbol_table[operand.symbol] = new Symbol_Table_Entry(false,  // global
                                                                      false); // defined
            }

            /* New Symbol in symbol_pool  */
            if ( ! curr_section->exists_in_symbol_pool(operand.symbol) && 
                 ! symbol_table[operand.symbol]->defined) // If it's defined don't create
            {
                curr_section->symbol_pool.insert( {operand.symbol, -1} );
            }


            /*

                                      **Usage**

                                    bne %r1, %r2, my_label
                                                  ~~~~~~~~
                                                    ^
                                ____________________|
                                |
                            my_label's value will be at the symbol_pool, after
                            the entire content of this current section and
                            after the literal_pool.

                            It will become this: (%r15 is pc)
                            (0xDDD is an offset from current PC to value that
                            is stored at the end of the section, after the
                            literal_pool)

                                   bne %r1, %r2, [%r15 + 0xDDD]
                                                 ~~~~~~~~~~~~~~
                                                       ^
                                    ___________________|
                                    |
                  **General**       |                       **Literal**
                                    |
                beq %gpr1, %gpr2, operand                  | if (gpr1 == gpr2) pc <= operand;



                 beq, because of the mode = 0x09
                 |
                 |
                 v  I            II            III           IV
                0011 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                MMMM==0b1001: if (gpr[B] == gpr[C]) pc<=mem32[gpr[A]+D];
            */
            int offset;

            if (symbol_table[operand.symbol]->defined &&
                symbol_table[operand.symbol]->in_section == curr_section->name)
            {
                offset = symbol_table[operand.symbol]->value - location_counter - 4;

                    /*
                        If the symbol is locally defined in this same section,
                        then, it can become essentially this instruction:

                        Although, we are using AAAA for 15, i.e. PC.


                                          **Usage**

                                        beq %r1, %r2, 0xABC
                                                      ~~~~~
                                                        ^
                                        ________________|
                                        |
                      **General**       |                       **Literal**
                                        |
                    beq %gpr1, %gpr2, operand                  | if (gpr1 == gpr2) pc <= operand;

                    Here, "operand" is just "offset",
                    but we're using pc.


                         beq, because of the mode = 0x01
                         |
                         |
                         v  I            II            III           IV
                        0011 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                        MMMM==0b0001: if (gpr[B] == gpr[C]) pc<=gpr[A]+D;
                    */

                    uint8_t op_code = 0x03;
                    uint8_t mode    = 0x01;

                    uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode  & 0x0F);
                    uint8_t second_byte = ((PC_IDX  << 4) & 0xF0) | (reg_1 & 0x0F);
                    uint8_t third_byte  = ((reg_2   << 4) & 0xF0) | (offset >> 8) &0x0F;
                    uint8_t fourth_byte  = offset & 0xFF;

                    curr_section->embed_bytes
                        ({first_byte, second_byte, third_byte, fourth_byte});


                    location_counter += ONE_INSTRUCTION_SIZE; // 4

                    break;
            }
            else if (curr_section->symbol_pool[operand.symbol] == EMPTY || 
                     symbol_table[operand.symbol]->defined) // But in some previous section
            {
                /* New Symbol in symbol_pool  */
                if ( ! curr_section->exists_in_symbol_pool(operand.symbol))
                {
                    curr_section->symbol_pool.insert( {operand.symbol, EMPTY} );
                }

                /*
                           index reg_1     index reg_2
                                   |____ _____|
                                       | |
                                       V v
                   XX XX XX XX ... 39 FR R? ??
                                   0  1  2  3
                                   ^
                                   |
                      _____________|
                      |
                    location_counter points here at the moment

                    This doesn't literally mean offset 0 from the beginning of
                    this section, it means whichever address location_counter
                    points to, it's the 0th byte, 1st byte, 2nd byte and 3rd
                    byte from that address.

                    Therefore, since we want to patch from the 2nd byte, we
                    must say:

                        location_counter + 2

                           index reg_1     index reg_2
                                   |____ _____|
                                       | |
                                       V v
                   XX XX XX XX ... 39 FR R? ??
                                   0  1  2  3
                                         ^
                                         |
                                   ______|
                                   |
                    which is "patch_address" in Forward_Reference_Table.

                */

                offset = 0; // 0x0000

                // Make FRT and put new_flink at the head of the list
                Forward_Reference_Table* new_flink =
                        new Forward_Reference_Table(location_counter + 2, // patch_address
                                                    -location_counter-4,  // FRT_addend
                                                    curr_section->name);  // in_section
                                                    // nullptr,
                                                    // 1,     // jump_like
                                                    // 0x31); // code

                new_flink->next = symbol_table[operand.symbol]->flink_head;
                symbol_table[operand.symbol]->flink_head = new_flink;

            }
            else
                offset = curr_section->symbol_pool[operand.symbol] - location_counter - 4;

            uint8_t op_code = 0x03;
            uint8_t mode    = 0x09;

            uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode  & 0x0F);
            uint8_t second_byte = ((PC_IDX  << 4) & 0xF0) | (reg_1 & 0x0F);
            uint8_t third_byte  = ((reg_2   << 4) & 0xF0) | ((offset >> 8) & 0x0F);
            uint8_t fourth_byte = offset & 0xFF;

            curr_section->embed_bytes
                ({first_byte, second_byte, third_byte, fourth_byte});

            location_counter += ONE_INSTRUCTION_SIZE; // 4

            break;
    }
}


void Assembler::instr_bne(uint32_t reg_1, uint32_t reg_2, Operand operand)
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_BNE\n";

    switch (operand.addr_mode)
    {
        case MEM_LIT:

            /* --printing-- */
            // printf("(Mode: MEM_LIT, literal = 0x%x)", operand.literal);

            if (fits_in_12_bits(operand.literal))
            {
                /*
                                      **Usage**

                                    bne %r1, %r2, 0xABC
                                                  ~~~~~
                                                    ^
                                    ________________|
                                    |
                  **General**       |                       **Literal**
                                    |
                bne %gpr1, %gpr2, operand                  | if (gpr1 != gpr2) pc <= operand;

                     bne, because of the mode = 0x02
                     |
                     |
                     v  I            II            III           IV
                    0011 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                    MMMM==0b0010: if (gpr[B] != gpr[C]) pc<=gpr[A]+D;
                */

                uint8_t op_code = 0x03;
                uint8_t mode    = 0x02;

                uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode  & 0x0F);
                uint8_t second_byte = ((UNUSED  << 4) & 0xF0) | (reg_1 & 0x0F);
                uint8_t third_byte  = ((reg_2   << 4) & 0xF0) | (operand.literal >> 8) &0x0F;
                uint8_t fourth_byte  = operand.literal & 0xFF;

                curr_section->embed_bytes
                    ({first_byte, second_byte, third_byte, fourth_byte});
            }
            else
            {

                if ( ! curr_section->exists_in_literal_pool(operand.literal))
                    curr_section->literal_pool.insert( {operand.literal, -1} );

                /*
                                      **Usage**

                                    bne %r1, %r2, 0xAABBCCDD
                                                  ~~~~~~~~~~~
                                                       ^
                                                       |
                                _______________________|
                                |
                            0xAABBCCDD cannot fit in 4B alongside op_code and
                            mode, therefore it will be in the literal_pool of
                            this section, immediately after the entire content
                            of this current section.

                            It will become this: (%r15 is pc)
                            (0xDDD is an offset from current PC to value that
                            is stored immediately at the end of the section)

                                   bne %r1, %r2, [%r15 + 0xDDD]
                                                 ~~~~~~~~~~~~~~
                                                       ^
                                    ___________________|
                                    |
                  **General**       |                       **Literal**
                                    |
                bne %gpr1, %gpr2, operand                  | if (gpr1 != gpr2) pc <= operand;


                     bne, because of the mode = 0x0A
                     |
                     |
                     v  I            II            III           IV
                    0011 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                    MMMM==0b1010: if (gpr[B] != gpr[C]) pc<=mem32[gpr[A]+D];
                */
                int offset;

                if (curr_section->literal_pool[operand.literal] == EMPTY)
                {
                    /*
                               index reg_1     index reg_2
                                       |____ _____|
                                           | |
                                           V v
                       XX XX XX XX ... 3A FR R? ??
                                       0  1  2  3
                                       ^
                                       |
                          _____________|
                          |
                        location_counter points here at the moment

                        This doesn't literally mean offset 0 from the beginning
                        of this section, it means whichever address
                        location_counter points to, it's the 0th byte, 1st
                        byte, 2nd byte and 3rd byte from that address.

                        Therefore, since we want to patch from the 2nd byte, we
                        must say:

                            location_counter + 2


                               index reg_1     index reg_2
                                       |____ _____|
                                           | |
                                           V v
                       XX XX XX XX ... 3A FR R? ??
                                       0  1  2  3
                                             ^
                                             |
                                       ______|
                                       |
                        which is "patch_address" in Forward_Reference_Table.

                    */

                    offset = 0; // 0x0000

                    // Make FRT and put new_flink at the head of the list
                    Forward_Reference_Table* new_flink =
                            new Forward_Reference_Table(location_counter + 2, // patch_address
                                                        -location_counter-4,  // FRT_addend
                                                        curr_section->name);  // in_section

                    // If it doesn't exist, create [literal, nullptr] entry
                    if (
                        umap_literals_FRTList.find(operand.literal)
                        == 
                        umap_literals_FRTList.end()
                       )
                    {
                        umap_literals_FRTList.insert( {operand.literal, nullptr} );
                    }

                    // Becomes "head" of the FRTList for that literal
                    new_flink->next = umap_literals_FRTList[operand.literal];
                    umap_literals_FRTList[operand.literal] = new_flink;
                }
                else
                {
                    offset = curr_section->literal_pool[operand.literal] - location_counter - 4;
                }

                uint8_t op_code = 0x03;
                uint8_t mode    = 0x0A;

                uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode  & 0x0F);
                uint8_t second_byte = ((PC_IDX  << 4) & 0xF0) | (reg_1 & 0x0F);
                uint8_t third_byte  = ((reg_2   << 4) & 0xF0) | ((offset >> 8) & 0x0F);
                uint8_t fourth_byte = offset & 0xFF;

                curr_section->embed_bytes
                    ({first_byte, second_byte, third_byte, fourth_byte});

            }


            location_counter += ONE_INSTRUCTION_SIZE; // 4

            break;

        case MEM_SYM:
            // printf("(Mode: MEM_SYM, symbol = %s)", operand.symbol);

            /* --printing-- */
            // std::cout << "(Mode: MEM_SYM, symbol " << operand.symbol << ")";


            /* New Symbol in symbol_table */
            if ( ! exists_in_symbol_table(operand.symbol))
            {
                symbol_table[operand.symbol] = new Symbol_Table_Entry(false,  // global
                                                                      false); // defined
            }

            /* New Symbol in symbol_pool  */
            if ( ! curr_section->exists_in_symbol_pool(operand.symbol) && 
                 ! symbol_table[operand.symbol]->defined) // If it's defined don't create
            {
                curr_section->symbol_pool.insert( {operand.symbol, -1} );
            }





            /*

                                      **Usage**

                                    bne %r1, %r2, my_label
                                                  ~~~~~~~~
                                                    ^
                                ____________________|
                                |
                            my_label's value will be at the symbol_pool, after
                            the entire content of this current section and
                            after the literal_pool.

                            It will become this: (%r15 is pc)
                            (0xDDD is an offset from current PC to value that
                            is stored at the end of the section, after the
                            literal_pool)

                                   bne %r1, %r2, [%r15 + 0xDDD]
                                                 ~~~~~~~~~~~~~~
                                                       ^
                                    ___________________|
                                    |
                  **General**       |                       **Literal**
                                    |
                bne %gpr1, %gpr2, operand              | if (gpr1 != gpr2) pc <= operand;


                 bne, because of the mode = 0x09
                 |
                 |
                 v  I            II            III           IV
                0011 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                MMMM==0b1010: if (gpr[B] != gpr[C]) pc<=mem32[gpr[A]+D];
            */
            int offset;

            if (symbol_table[operand.symbol]->defined &&
                symbol_table[operand.symbol]->in_section == curr_section->name)
            {
                offset = symbol_table[operand.symbol]->value - location_counter - 4;


                    /*
                        If the symbol is locally defined in this same section,
                        then, it can become essentially this instruction:

                        Although, we are using AAAA for 15, i.e. PC.

                                          **Usage**

                                        bne %r1, %r2, 0xABC
                                                      ~~~~~
                                                        ^
                                        ________________|
                                        |
                      **General**       |                       **Literal**
                                        |
                    bne %gpr1, %gpr2, operand                  | if (gpr1 != gpr2) pc <= operand;

                    Here, "operand" is just "offset",
                    but we're using pc.


                         bne, because of the mode = 0x02
                         |
                         |
                         v  I            II            III           IV
                        0011 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                        MMMM==0b0010: if (gpr[B] != gpr[C]) pc<=gpr[A]+D;
                    */

                    uint8_t op_code = 0x03;
                    uint8_t mode    = 0x02;

                    uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode  & 0x0F);
                    uint8_t second_byte = ((PC_IDX  << 4) & 0xF0) | (reg_1 & 0x0F);
                    uint8_t third_byte  = ((reg_2   << 4) & 0xF0) | (offset >> 8) &0x0F;
                    uint8_t fourth_byte  = offset & 0xFF;

                    curr_section->embed_bytes
                        ({first_byte, second_byte, third_byte, fourth_byte});

                    location_counter += ONE_INSTRUCTION_SIZE; // 4

                    break;
            }
            else if (curr_section->symbol_pool[operand.symbol] == EMPTY || 
                     symbol_table[operand.symbol]->defined) // But in some previous section
            {
                /* New Symbol in symbol_pool  */
                if ( ! curr_section->exists_in_symbol_pool(operand.symbol))
                {
                    curr_section->symbol_pool.insert( {operand.symbol, EMPTY} );
                }

                /*
                           index reg_1     index reg_2
                                   |____ _____|
                                       | |
                                       V v
                   XX XX XX XX ... 3A FR R? ??
                                   0  1  2  3
                                   ^
                                   |
                      _____________|
                      |
                    location_counter points here at the moment

                    This doesn't literally mean offset 0 from the beginning of
                    this section, it means whichever address location_counter
                    points to, it's the 0th byte, 1st byte, 2nd byte and 3rd
                    byte from that address.

                    Therefore, since we want to patch from the 2nd byte, we
                    must say:

                        location_counter + 2

                           index reg_1     index reg_2
                                   |____ _____|
                                       | |
                                       V v
                   XX XX XX XX ... 3A FR R? ??
                                   0  1  2  3
                                         ^
                                         |
                                   ______|
                                   |
                    which is "patch_address" in Forward_Reference_Table.

                */

                offset = 0; // 0x0000

                // Make FRT and put new_flink at the head of the list
                Forward_Reference_Table* new_flink =
                        new Forward_Reference_Table(location_counter + 2, // patch_address
                                                    -location_counter-4,  // FRT_addend
                                                    curr_section->name);  // in_section
                                                    // nullptr, // next
                                                    // 2,     // jump_like
                                                    // 0x32); // code

                new_flink->next = symbol_table[operand.symbol]->flink_head;
                symbol_table[operand.symbol]->flink_head = new_flink;

            }
            else
                offset = curr_section->symbol_pool[operand.symbol] - location_counter - 4;

            uint8_t op_code = 0x03;
            uint8_t mode    = 0x0A;

            uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode  & 0x0F);
            uint8_t second_byte = ((PC_IDX  << 4) & 0xF0) | (reg_1 & 0x0F);
            uint8_t third_byte  = ((reg_2   << 4) & 0xF0) | ((offset >> 8) & 0x0F);
            uint8_t fourth_byte = offset & 0xFF;

            curr_section->embed_bytes
                ({first_byte, second_byte, third_byte, fourth_byte});


            location_counter += ONE_INSTRUCTION_SIZE; // 4

            break;
    }
}


void Assembler::instr_bgt(uint32_t reg_1, uint32_t reg_2, Operand operand)
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_BGT\n";

    switch (operand.addr_mode)
    {
        case MEM_LIT:

            /* --printing-- */
            // printf("(Mode: MEM_LIT, literal = 0x%x)", operand.literal);

            if (fits_in_12_bits(operand.literal))
            {
                /*
                                      **Usage**

                                    bgt %r1, %r2, 0xABC
                                                  ~~~~~
                                                    ^
                                    ________________|
                                    |
                  **General**       |                       **Literal**
                                    |
                bgt %gpr1, %gpr2, operand                  | if (gpr1 signed> gpr2) pc <= operand;



                     bgt, because of the mode = 0x03
                     |
                     |
                     v  I            II            III           IV
                    0011 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                    MMMM==0b0011: if (gpr[B] signed> gpr[C]) pc<=gpr[A]+D;
                */

                uint8_t op_code = 0x03;
                uint8_t mode    = 0x03;

                uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode  & 0x0F);
                uint8_t second_byte = ((UNUSED  << 4) & 0xF0) | (reg_1 & 0x0F);
                uint8_t third_byte  = ((reg_2   << 4) & 0xF0) | (operand.literal >> 8) &0x0F;
                uint8_t fourth_byte  = operand.literal & 0xFF;

                curr_section->embed_bytes
                    ({first_byte, second_byte, third_byte, fourth_byte});
            }
            else
            {

                if ( ! curr_section->exists_in_literal_pool(operand.literal))
                    curr_section->literal_pool.insert( {operand.literal, -1} );


                /*
                                      **Usage**

                                    bgt %r1, %r2, 0xAABBCCDD
                                                  ~~~~~~~~~~~
                                                       ^
                                                       |
                                _______________________|
                                |
                            0xAABBCCDD cannot fit in 4B alongside op_code and
                            mode, therefore it will be in the literal_pool of
                            this section, immediately after the entire content
                            of this current section.

                            It will become this: (%r15 is pc)
                            (0xDDD is an offset from current PC to value that
                            is stored immediately at the end of the section)

                                   bgt %r1, %r2, [%r15 + 0xDDD]
                                                 ~~~~~~~~~~~~~~
                                                       ^
                                    ___________________|
                                    |
                  **General**       |                       **Literal**
                                    |
                bgt %gpr1, %gpr2, operand                  | if (gpr1 signed> gpr2) pc <= operand;


                     bgt, because of the mode = 0x0B
                     |
                     |
                     v  I            II            III           IV
                    0011 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                    MMMM==0b1011: if (gpr[B] signed> gpr[C]) pc<=mem32[gpr[A]+D];
                */
                int offset;

                if (curr_section->literal_pool[operand.literal] == EMPTY)
                {
                    /*
                               index reg_1     index reg_2
                                       |____ _____|
                                           | |
                                           V v
                       XX XX XX XX ... 3B FR R? ??
                                       0  1  2  3
                                       ^
                                       |
                          _____________|
                          |
                        location_counter points here at the moment

                        This doesn't literally mean offset 0 from the beginning
                        of this section, it means whichever address
                        location_counter points to, it's the 0th byte, 1st
                        byte, 2nd byte and 3rd byte from that address.

                        Therefore, since we want to patch from the 2nd byte, we
                        must say:

                            location_counter + 2


                               index reg_1     index reg_2
                                       |____ _____|
                                           | |
                                           V v
                       XX XX XX XX ... 3B FR R? ??
                                       0  1  2  3
                                             ^
                                             |
                                       ______|
                                       |
                        which is "patch_address" in Forward_Reference_Table.

                    */

                    offset = 0; // 0x0000

                    // Make FRT and put new_flink at the head of the list
                    Forward_Reference_Table* new_flink =
                            new Forward_Reference_Table(location_counter + 2, // patch_address
                                                        -location_counter-4,  // FRT_addend
                                                        curr_section->name);  // in_section

                    // If it doesn't exist, create [literal, nullptr] entry
                    if (
                        umap_literals_FRTList.find(operand.literal)
                        == 
                        umap_literals_FRTList.end()
                       )
                    {
                        umap_literals_FRTList.insert( {operand.literal, nullptr} );
                    }

                    // Becomes "head" of the FRTList for that literal
                    new_flink->next = umap_literals_FRTList[operand.literal];
                    umap_literals_FRTList[operand.literal] = new_flink;
                }
                else
                {
                    offset = curr_section->literal_pool[operand.literal] - location_counter - 4;
                }

                uint8_t op_code = 0x03;
                uint8_t mode    = 0x0B;

                uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode  & 0x0F);
                uint8_t second_byte = ((PC_IDX  << 4) & 0xF0) | (reg_1 & 0x0F);
                uint8_t third_byte  = ((reg_2   << 4) & 0xF0) | ((offset >> 8) & 0x0F);
                uint8_t fourth_byte = offset & 0xFF;

                curr_section->embed_bytes
                    ({first_byte, second_byte, third_byte, fourth_byte});
            }


            location_counter += ONE_INSTRUCTION_SIZE; // 4

            break;

        case MEM_SYM:
            // printf("(Mode: MEM_SYM, symbol = %s)", operand.symbol);

            /* --printing-- */
            // std::cout << "(Mode: MEM_SYM, symbol " << operand.symbol << ")";


            /* New Symbol in symbol_table */
            if ( ! exists_in_symbol_table(operand.symbol))
            {
                symbol_table[operand.symbol] = new Symbol_Table_Entry(false,  // global
                                                                      false); // defined
            }

            /* New Symbol in symbol_pool  */
            if ( ! curr_section->exists_in_symbol_pool(operand.symbol) && 
                 ! symbol_table[operand.symbol]->defined) // If it's defined don't create
            {
                curr_section->symbol_pool.insert( {operand.symbol, -1} );
            }



            /*

                                      **Usage**

                                    bgt %r1, %r2, my_label
                                                  ~~~~~~~~
                                                    ^
                                ____________________|
                                |
                            my_label's value will be at the symbol_pool, after
                            the entire content of this current section and
                            after the literal_pool.

                            It will become this: (%r15 is pc)
                            (0xDDD is an offset from current PC to value that
                            is stored at the end of the section, after the
                            literal_pool)

                                   bgt %r1, %r2, [%r15 + 0xDDD]
                                                 ~~~~~~~~~~~~~~
                                                       ^
                                    ___________________|
                                    |
                  **General**       |                       **Literal**
                                    |
                bgt %gpr1, %gpr2, operand              | if (gpr1 signed> gpr2) pc <= operand;


                 bgt, because of the mode = 0x0B
                 |
                 |
                 v  I            II            III           IV
                0011 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                MMMM==0b1011: if (gpr[B] signed> gpr[C]) pc<=mem32[gpr[A]+D];
            */
            int offset;

            if (symbol_table[operand.symbol]->defined &&
                symbol_table[operand.symbol]->in_section == curr_section->name)
            {
                offset = symbol_table[operand.symbol]->value - location_counter - 4;


                    /*
                        If the symbol is locally defined in this same section,
                        then, it can become essentially this instruction:

                        Although, we are using AAAA for 15, i.e. PC.

                                          **Usage**

                                        bgt %r1, %r2, 0xABC
                                                      ~~~~~
                                                        ^
                                        ________________|
                                        |
                      **General**       |                       **Literal**
                                        |
                    bgt %gpr1, %gpr2, operand                  | if (gpr1 signed> gpr2) pc <= operand;

                    Here, "operand" is just "offset",
                    but we're using pc.



                         bgt, because of the mode = 0x03
                         |
                         |
                         v  I            II            III           IV
                        0011 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                        MMMM==0b0011: if (gpr[B] signed> gpr[C]) pc<=gpr[A]+D;
                    */

                    uint8_t op_code = 0x03;
                    uint8_t mode    = 0x03;

                    uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode  & 0x0F);
                    uint8_t second_byte = ((PC_IDX  << 4) & 0xF0) | (reg_1 & 0x0F);
                    uint8_t third_byte  = ((reg_2   << 4) & 0xF0) | (offset >> 8) &0x0F;
                    uint8_t fourth_byte  = offset & 0xFF;

                    curr_section->embed_bytes
                        ({first_byte, second_byte, third_byte, fourth_byte});


                    location_counter += ONE_INSTRUCTION_SIZE; // 4

                    break;
            }
            else if (curr_section->symbol_pool[operand.symbol] == EMPTY || 
                     symbol_table[operand.symbol]->defined) // But in some previous section
            {
                /* New Symbol in symbol_pool  */
                if ( ! curr_section->exists_in_symbol_pool(operand.symbol))
                {
                    curr_section->symbol_pool.insert( {operand.symbol, EMPTY} );
                }

                /*
                           index reg_1     index reg_2
                                   |____ _____|
                                       | |
                                       V v
                   XX XX XX XX ... 39 FR R? ??
                                   0  1  2  3
                                   ^
                                   |
                      _____________|
                      |
                    location_counter points here at the moment

                    This doesn't literally mean offset 0 from the beginning of
                    this section, it means whichever address location_counter
                    points to, it's the 0th byte, 1st byte, 2nd byte and 3rd
                    byte from that address.

                    Therefore, since we want to patch from the 2nd byte, we
                    must say:

                        location_counter + 2

                           index reg_1     index reg_2
                                   |____ _____|
                                       | |
                                       V v
                   XX XX XX XX ... 39 FR R? ??
                                   0  1  2  3
                                         ^
                                         |
                                   ______|
                                   |
                    which is "patch_address" in Forward_Reference_Table.

                */

                offset = 0; // 0x0000

                // Make FRT and put new_flink at the head of the list
                Forward_Reference_Table* new_flink =
                        new Forward_Reference_Table(location_counter + 2, // patch_address
                                                    -location_counter-4,  // FRT_addend
                                                    curr_section->name);  // in_section
                                                    // nullptr,
                                                    // 3,     // jump_like
                                                    // 0x33); // code

                new_flink->next = symbol_table[operand.symbol]->flink_head;
                symbol_table[operand.symbol]->flink_head = new_flink;

            }
            else
                offset = curr_section->symbol_pool[operand.symbol] - location_counter - 4;

            uint8_t op_code = 0x03;
            uint8_t mode    = 0x0B;

            uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode  & 0x0F);
            uint8_t second_byte = ((PC_IDX  << 4) & 0xF0) | (reg_1 & 0x0F);
            uint8_t third_byte  = ((reg_2   << 4) & 0xF0) | ((offset >> 8) & 0x0F);
            uint8_t fourth_byte = offset & 0xFF;

            curr_section->embed_bytes
                ({first_byte, second_byte, third_byte, fourth_byte});


            location_counter += ONE_INSTRUCTION_SIZE; // 4

            break;
    }
}


void Assembler::instr_push(uint32_t reg_src)
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_PUSH\n";

    /*
        "push" instruction is actually a "st" instruction with a right mode.

                              **Usage**

                            push %r1




          **General**                               **Literal**

        push %gpr                                 | sp <= sp - 4; mem32[sp] <= gpr;




            I             II             III             IV
        1000 MMMM  |  AAAA BBBB   |   CCCC DDDD   |   DDDD DDDD

        st = 8
            MMMM == 1
        st  MMMM == 0b0001: gpr[A]<=gpr[A]+D; mem32[gpr[A]]<=gpr[C];


        Two important things regarding the "Stack pointer", i.e. "SP":

        1. Stack "grows" toward lower addresses.

        2. Stack pointer contains the address of the occupied location at the
           top of the stack.

    */

    uint8_t op_code = 0x8;
    uint8_t mode    = 0x1; // mode <==> MMMM

    // Because the stack "grows" toward lower addresses, we have to "add" -4
    uint16_t D_12_bit = negative_value(ONE_INSTRUCTION_SIZE); // Which is 0xFFC

    // -4 == 0xFFC in 2's complement

    uint8_t first_byte  = (op_code << 4) & 0xF0  | (mode   & 0x0F);
    uint8_t second_byte = (SP_IDX  << 4) & 0xF0  | (UNUSED & 0x0F);
    uint8_t third_byte  = (reg_src << 4) & 0xF0  | ((D_12_bit >> 8) & 0x0F);
    uint8_t fourth_byte = D_12_bit       & 0xFF; // lowest 8 bits

    curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

    location_counter += ONE_INSTRUCTION_SIZE; // 4
}


void Assembler::instr_pop(uint32_t reg_dst)
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_POP\n";

    /*
        "pop" instruction is actually a "ld" instruction with a right mode.

                              **Usage**

                            pop %r1




          **General**                               **Literal**

        pop %gpr                                  |    gpr <= mem32[sp]; sp <= sp + 4;




            I             II             III             IV
        1001 MMMM  |  AAAA BBBB   |   CCCC DDDD   |   DDDD DDDD
          ^
          |
          |
         ld


        "pop" to one of the 16 GRPs(from 0 to 15), specified by B.

        B is 4 bits, which means that it can indeed represent all 16
        indices.

        ld = 9
           MMMM == 3
        ld MMMM==0b0011: gpr[A]<=mem32[gpr[B]]; gpr[B]<=gpr[B]+D;

        (First takes the values from the top of the stack, then increments SP)


        Two important thing regarding the "Stack pointer", i.e. "SP":

        1. Stack "grows" toward lower addresses.

        2. Stack pointer contains the address of the occupied location at the
           top of the stack.

    */

    uint8_t op_code = 0x9;
    uint8_t mode    = 0x3; // mode <==> MMMM

    // Because the stack "grows" toward lower addresses, and we are poppin
    // now, we have to add 4. Positive 4.
    uint16_t D_12_bit = ONE_INSTRUCTION_SIZE;

    uint8_t first_byte  = (op_code << 4) & 0xF0  | (mode    & 0x0F);
    uint8_t second_byte = (reg_dst << 4) & 0xF0  | (SP_IDX & 0x0F);
    uint8_t third_byte  = (UNUSED  << 4) & 0xF0  | ((D_12_bit >> 8) & 0x0F); // Tehcnically unused
    uint8_t fourth_byte = D_12_bit       & 0xFF; // lowest 8 bits

    curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

    location_counter += ONE_INSTRUCTION_SIZE; // 4
}


void Assembler::instr_xchg(uint32_t reg_src, uint32_t reg_dst)
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_XCHG\n";

    /*
                              **Usage**

                            xchg %r1, %r2




          **General**                               **Literal**

        xchg %gprS, %gprD                      | temp <= gprD; gprD <= gprS; gprS <= temp;



        xchg %gprS, %gprD
         |
         |
         v  I            II           III            IV
        0100 0000  | 0000 BBBB  |  CCCC 0000  |  0000 0000
         4    0        0   B         C   0        0    0


        temp<=gpr[B]; gpr[B]<=gpr[C]; gpr[C]<=temp;
    */

    uint8_t op_code = 0x4;
    uint8_t mode    = 0x0; // mode <==> MMMM

    uint8_t first_byte  = (op_code << 4) & 0xF0  | (mode    & 0x0F);
    uint8_t second_byte = (UNUSED  << 4) & 0xF0  | (reg_dst & 0x0F);
    uint8_t third_byte  = (reg_src << 4) & 0xF0  | (UNUSED  & 0x0F);
    uint8_t fourth_byte = UNUSED; // 0x00

    curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

    location_counter += ONE_INSTRUCTION_SIZE; // 4
}


void Assembler::instr_add(uint32_t reg_src, uint32_t reg_dst)
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_ADD\n";

    /*
                              **Usage**

                            add %r1, %r2




          **General**                               **Literal**

        add %gprS, %gprD                       |     gprD <= gprD + gprS;




        add
         |
         |
         v  I             II           III            IV
        0101 MMMM  |  AAAA BBBB  |  CCCC 0000  |  0000 0000
         5    0        A     B       C     0       0     0


        MMMM == 0
        MMMM == 0b0000: gpr[A]<=gpr[B] + gpr[C]; // add
    */
    uint8_t op_code = 0x5;
    uint8_t mode    = 0x0; // mode <==> MMMM

    uint8_t first_byte  = (op_code << 4) & 0xF0  | (mode    & 0x0F);
    uint8_t second_byte = (reg_dst << 4) & 0xF0  | (reg_dst & 0x0F);
    uint8_t third_byte  = (reg_src << 4) & 0xF0  | (UNUSED  & 0x0F);
    uint8_t fourth_byte = UNUSED; // 0x00

    curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

    location_counter += ONE_INSTRUCTION_SIZE; // 4
}


void Assembler::instr_sub(uint32_t reg_src, uint32_t reg_dst)
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_SUB\n";

    /*
                              **Usage**

                            sub %r1, %r2




          **General**                               **Literal**

        sub %gprS, %gprD                       |     gprD <= gprD - gprS;



        sub
         |
         |
         v  I             II           III            IV
        0101 MMMM  |  AAAA BBBB  |  CCCC 0000  |  0000 0000
         5    1        A     B       C     0       0     0


        MMMM == 1
        MMMM == 0b0001: gpr[A]<=gpr[B] - gpr[C]; // sub

    */
    uint8_t op_code = 0x5;
    uint8_t mode    = 0x1; // mode <==> MMMM

    uint8_t first_byte  = (op_code << 4) & 0xF0  | (mode    & 0x0F);
    uint8_t second_byte = (reg_dst << 4) & 0xF0  | (reg_dst & 0x0F);
    uint8_t third_byte  = (reg_src << 4) & 0xF0  | (UNUSED  & 0x0F);
    uint8_t fourth_byte = UNUSED; // 0x00

    curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

    location_counter += ONE_INSTRUCTION_SIZE; // 4
}


void Assembler::instr_mul(uint32_t reg_src, uint32_t reg_dst)
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_MUL\n";

    /*
                              **Usage**

                            mul %r1, %r2




          **General**                               **Literal**

        mul %gprS, %gprD                       |     gprD <= gprD * gprS;


        mul
         |
         |
         v  I             II           III            IV
        0101 MMMM  |  AAAA BBBB  |  CCCC 0000  |  0000 0000
         5    2        A     B       C     0       0     0


        MMMM == 2
        MMMM == 0b0010: gpr[A]<=gpr[B] * gpr[C]; // mul

    */
    uint8_t op_code = 0x5;
    uint8_t mode    = 0x2; // mode <==> MMMM

    uint8_t first_byte  = (op_code << 4) & 0xF0  | (mode    & 0x0F);
    uint8_t second_byte = (reg_dst << 4) & 0xF0  | (reg_dst & 0x0F);
    uint8_t third_byte  = (reg_src << 4) & 0xF0  | (UNUSED  & 0x0F);
    uint8_t fourth_byte = UNUSED; // 0x00

    curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

    location_counter += ONE_INSTRUCTION_SIZE; // 4
}


void Assembler::instr_div(uint32_t reg_src, uint32_t reg_dst)
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_DIV\n";

    /*
                              **Usage**

                            div %r1, %r2




          **General**                               **Literal**

        div %gprS, %gprD                       |     gprD <= gprD / gprS;

        div
         |
         |
         v  I             II           III            IV
        0101 MMMM  |  AAAA BBBB  |  CCCC 0000  |  0000 0000
         5    3        A     B       C     0       0     0


        MMMM == 3
        MMMM == 0b0011: gpr[A]<=gpr[B] / gpr[C]; // div

    */
    uint8_t op_code = 0x5;
    uint8_t mode    = 0x3; // mode <==> MMMM

    uint8_t first_byte  = (op_code << 4) & 0xF0  | (mode    & 0x0F);
    uint8_t second_byte = (reg_dst << 4) & 0xF0  | (reg_dst & 0x0F);
    uint8_t third_byte  = (reg_src << 4) & 0xF0  | (UNUSED  & 0x0F);
    uint8_t fourth_byte = UNUSED; // 0x00

    curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

    location_counter += ONE_INSTRUCTION_SIZE; // 4
}


void Assembler::instr_not(uint32_t reg)
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_NOT\n";

    /*
                              **Usage**

                            not %r1




          **General**                               **Literal**

        not %gpr                               |     gpr <= ~gpr;




            I            II            III           IV
        0110 MMMM  |  AAAA BBBB  |  CCCC 0000  |  0000 0000
         6    0        A    B        C     0       0    0

        MMMM==0b0000: gpr[A]<=~gpr[B];
                       dst      src

    */
    uint8_t op_code = 0x6;
    uint8_t mode    = 0x0; // mode <==> MMMM

    uint8_t first_byte  = (op_code << 4) & 0xF0  | (mode & 0x0F);
    uint8_t second_byte = (reg     << 4) & 0xF0  | (reg  & 0x0F);
    uint8_t third_byte  = UNUSED; // 0x00
    uint8_t fourth_byte = UNUSED; // 0x00

    curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

    location_counter += ONE_INSTRUCTION_SIZE; // 4
}


void Assembler::instr_and(uint32_t reg_src, uint32_t reg_dst)
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_AND\n";

    /*
                              **Usage**

                            and %r1, %r2




          **General**                               **Literal**

        and %gprS, %gprD                       |     gprD <= gprD & gprS;

        and
         |
         |
         v
        0110 MMMM  |  AAAA BBBB  |  CCCC 0000  |  0000 0000
         6    1        A    B        C     0       0    0

        MMMM==0b0001: gpr[A]<=gpr[B] & gpr[C];
                       dst      src     dst

        A <==> C
    */
    uint8_t op_code = 0x6;
    uint8_t mode    = 0x1; // mode <==> MMMM

    uint8_t first_byte  = (op_code << 4) & 0xF0 | (mode    & 0x0F);
    uint8_t second_byte = (reg_dst << 4) & 0xF0 | (reg_src & 0x0F);
    uint8_t third_byte  = (reg_dst << 4) & 0xF0 | (UNUSED  & 0x0F);
    uint8_t fourth_byte = UNUSED; // 0x00

    curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

    location_counter += ONE_INSTRUCTION_SIZE; // 4
}


void Assembler::instr_or(uint32_t reg_src, uint32_t reg_dst)
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_OR\n";

    /*
                             **Usage**

                            or %r1, %r2




          **General**                               **Literal**

        or %gprS, %gprD                        |     gprD <= gprD | gprS;



            I            II            III           III
        0110 MMMM  |  AAAA BBBB  |  CCCC 0000  |  0000 0000
         6    2        A    B        C     0       0    0

        MMMM==0b0010: gpr[A]<=gpr[B] | gpr[C];
                       dst      src     dst

    */

    uint8_t op_code = 0x6;
    uint8_t mode    = 0x2; // mode <==> MMMM

    uint8_t first_byte  = (op_code << 4) & 0xF0 | (mode    & 0x0F);
    uint8_t second_byte = (reg_dst << 4) & 0xF0 | (reg_src & 0x0F);
    uint8_t third_byte  = (reg_dst << 4) & 0xF0 | (UNUSED  & 0x0F);
    uint8_t fourth_byte = UNUSED; // 0x00

    curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

    location_counter += ONE_INSTRUCTION_SIZE; // 4
}


void Assembler::instr_xor(uint32_t reg_src, uint32_t reg_dst)
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_XOR\n";

    /*
                              **Usage**

                            xor %r1, %r2




          **General**                               **Literal**

        xor %gprS, %gprD                       |     gprD <= gprD ^ gprS;



            I            II            III           IV
        0110 MMMM  |  AAAA BBBB  |  CCCC 0000  |  0000 0000
         6    3        A    B        C     0       0    0

        MMMM==0b0011: gpr[A]<=gpr[B] ^ gpr[C];
                       dst      src     dst
    */
    uint8_t op_code = 0x6;
    uint8_t mode    = 0x3; // mode <==> MMMM

    uint8_t first_byte  = (op_code << 4) & 0xF0 | (mode    & 0x0F);
    uint8_t second_byte = (reg_dst << 4) & 0xF0 | (reg_src & 0x0F);
    uint8_t third_byte  = (reg_dst << 4) & 0xF0 | (UNUSED  & 0x0F);
    uint8_t fourth_byte = UNUSED; // 0x00

    curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

    location_counter += ONE_INSTRUCTION_SIZE; // 4
}


void Assembler::instr_shl(uint32_t reg_src, uint32_t reg_dst)
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_SHL\n";

    /*
                              **Usage**

                            shl %r1, %r2




          **General**                               **Literal**

        shl %gprS, %gprD                       |     gprD <= gprD << gprS;



        shl
         |
         |
         v
        0111 MMMM  |  AAAA BBBB  |  CCCC 0000  |  0000 0000
         7     M       A    B        C     0        0    0

        MMMM == 0
        MMMM == 0b0000: gpr[A]<=gpr[B] << gpr[C];
                         dst     src       dst

        A <==> C
    */

    uint8_t op_code = 0x7;
    uint8_t mode    = 0x0; // mode <==> MMMM

    uint8_t first_byte  = (op_code << 4) & 0xF0 | (mode    & 0x0F);
    uint8_t second_byte = (reg_dst << 4) & 0xF0 | (reg_dst & 0x0F); // Changed
    uint8_t third_byte  = (reg_src << 4) & 0xF0 | (UNUSED  & 0x0F);
    uint8_t fourth_byte = UNUSED; // 0x00

    curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

    location_counter += ONE_INSTRUCTION_SIZE; // 4
}


void Assembler::instr_shr(uint32_t reg_src, uint32_t reg_dst)
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_SHR\n";

    /*
                              **Usage**

                            shr %r1, %r2




          **General**                               **Literal**

        shr %gprS, %gprD                       |     gprD <= gprD >> gprS;


        shr
         |
         |
         v
        0111 MMMM  |  AAAA BBBB  |  CCCC 0000  |  0000 0000
         7     1       A    B        C     0        0    0

        MMMM == 1
        MMMM==0b0001: gpr[A]<=gpr[B] >> gpr[C];
                         dst     src       dst
    */

    uint8_t op_code = 0x7;
    uint8_t mode    = 0x1; // mode <==> MMMM

    uint8_t first_byte  = (op_code << 4) & 0xF0 | (mode    & 0x0F);
    uint8_t second_byte = (reg_dst << 4) & 0xF0 | (reg_dst & 0x0F);
    uint8_t third_byte  = (reg_src << 4) & 0xF0 | (UNUSED  & 0x0F);
    uint8_t fourth_byte = UNUSED; // 0x00

    curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

    location_counter += ONE_INSTRUCTION_SIZE; // 4
}



/*
    ld "operand":

    LIT:                + $<literal>
    SYM:                + $<simbol>
    MEM_LIT:            + <literal>
    MEM_SYM:            + <simbol>
    REG:                + %<reg>
    MEM_REG:            + [%<reg>]
    MEM_REG_PLUS_LIT:   + [%<reg> + <literal>]
    MEM_REG_PLUS_SYM:   + [%<reg> + <simbol>]


    TODO: SYM addressing modes can have symbol_table[opr_src.symbol] ???
    DONE: NO, they CANNOT!!! Every symbol's value will be at the symbol
          pool, not matter how small or big!

*/
void Assembler::instr_ld(Operand opr_src, uint32_t reg_dst)
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_LD:";

    switch (opr_src.addr_mode)
    {
        case LIT:
        {

            // std::cout << " (Mode: LIT, src:literal = " << opr_src.literal;

            /* --printing-- */
            // printf("(Mode: LIT, src: literal = %2x", opr_src.literal);

            if (fits_in_12_bits(opr_src.literal))
            {
                /*
                    0xABC can INDEED fit in 12 bits

                                          **Usage**
                                       ld $0x1EA, %r1
                                          ~~~~~~  ~~~
                                             ^     ^
                                   __________|     |
                                   |               |
                                   |           ____|
                                   |           |
                      **General**  |           |                **Literal**
                        ___________|           |
                        |                      |
                    ld operand, %gpr -----------           |   gpr <= operand

                   ld
                    |
                    |
                    v  I            II            III           IV
                   1001 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                   MMMM==0b0001: gpr[A]<=gpr[B]+D;

                 */

                uint8_t op_code = 0x09;
                uint8_t mode    = 0x01;

                uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode   & 0x0F);
                uint8_t second_byte = ((reg_dst << 4) & 0xF0) | (UNUSED & 0x0F);
                uint8_t third_byte  = ((UNUSED  << 4) & 0xF0) | ((opr_src.literal >> 8) & 0x0F);
                uint8_t fourth_byte = opr_src.literal & 0xFF;

                curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});
            }
            else
            {

                if ( ! curr_section->exists_in_literal_pool(opr_src.literal))
                    curr_section->literal_pool.insert( {opr_src.literal, -1} );


                /*

                                          **Usage**
                                       ld $0xAABBCCDD, %r1
                                          ~~~~~~~~~~~  ~~~~
                                              ^
                                              |
                                ______________|
                                |
                            0xAABBCCDD cannot fit in 4B alongside op_code and
                            mode, therefore it will be in the literal_pool of
                            this section, immediately after the entire content
                            of this current section.

                            It will become this: (%r15 is pc)
                            (0xDDD is an offset from current PC to value that
                            is stored immediately at the end of the section)

                                   ld [%r15 + 0xDDD], %r1
                                      ~~~~~~~~~~~~~~  ~~~
                                             ^          ^
                                   __________|          |
                                   |                    |
                                   |           _________|
                                   |           |
                      **General**  |           |                **Literal**
                        ___________|           |
                        |                      |
                    ld operand, %gpr -----------           |   gpr <= operand

                    ld
                    |
                    |
                    v  I            II            III           IV
                    1001 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                    MMMM==0b0010: gpr[A]<=mem32[gpr[B]+gpr[C]+D];
                */
                int offset;

                if (curr_section->literal_pool[opr_src.literal] == EMPTY)
                {
                    /*
                               index reg_dst 
                                       |___  
                                          |  
                                          V  
                       XX XX XX XX ... 92 RF 0? ??
                                       0  1  2  3
                                       ^
                                       |
                          _____________|
                          |
                        location_counter points here at the moment

                        This doesn't literally mean offset 0 from the beginning
                        of this section, it means whichever address
                        location_counter points to, it's the 0th byte, 1st
                        byte, 2nd byte and 3rd byte from that address.

                        Therefore, since we want to patch from the 2nd byte, we
                        must say:

                            location_counter + 2


                               index reg_dst 
                                       |___  
                                          |  
                                          V  
                       XX XX XX XX ... 92 RF 0? ??
                                       0  1  2  3
                                             ^
                                             |
                                       ______|
                                       |
                        which is "patch_address" in Forward_Reference_Table.

                    */

                    offset = 0; // 0x0000

                    // Make FRT and put new_flink at the head of the list
                    Forward_Reference_Table* new_flink =
                            new Forward_Reference_Table(location_counter + 2, // patch_address
                                                        -location_counter-4,  // FRT_addend
                                                        curr_section->name);  // in_section

                    // If it doesn't exist, create [literal, nullptr] entry
                    if (
                        umap_literals_FRTList.find(opr_src.literal)
                        == 
                        umap_literals_FRTList.end()
                       )
                    {
                        umap_literals_FRTList.insert( {opr_src.literal, nullptr} );
                    }

                    // Becomes "head" of the FRTList for that literal
                    new_flink->next = umap_literals_FRTList[opr_src.literal];
                    umap_literals_FRTList[opr_src.literal] = new_flink;
                }
                else
                {
                    offset = curr_section->literal_pool[opr_src.literal] - location_counter - 4;
                }

                uint8_t op_code = 0x09;
                uint8_t mode    = 0x02;

                uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode   & 0x0F);
                uint8_t second_byte = ((reg_dst << 4) & 0xF0) | (PC_IDX & 0x0F);
                uint8_t third_byte  = ((UNUSED  << 4) & 0xF0) | ((offset >> 8) & 0x0F);
                uint8_t fourth_byte = offset & 0xFF;

                curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});
            }

            location_counter += ONE_INSTRUCTION_SIZE; // 4

            break;
        }


        case SYM:
        {
            /* --printing-- */
            // std::cout << " (Mode: SYM, src:symbol = " << opr_src.symbol;

            /* New Symbol in symbol_table */
            if ( ! exists_in_symbol_table(opr_src.symbol))
            {
                symbol_table[opr_src.symbol] = new Symbol_Table_Entry(false,  // global
                                                                      false); // defined
            }

            /* New Symbol in symbol_pool  */
            if ( ! curr_section->exists_in_symbol_pool(opr_src.symbol) && 
                 ! symbol_table[opr_src.symbol]->defined) // If it's defined don't create
            {
                curr_section->symbol_pool.insert( {opr_src.symbol, -1} );
            }



            /*
                                          **Usage**
                                       ld $my_symbol, %r1
                                          ~~~~~~~~~~  ~~~~
                                             ^
                                _____________|
                                |
                            my_symbol's value will be at the symbol_pool,
                            after the entire content of this current section
                            and after the literal_pool.

                            It will become this: (%r15 is pc)
                            (0xDDD is an offset from current PC to value that
                            is stored at the end of the section, after the
                            literal_pool)

                                   ld [%r15 + 0xDDD], %r1
                                      ~~~~~~~~~~~~~~  ~~~
                                             ^         ^
                                   __________|         |
                                   |                   |
                                   |           ________|
                                   |           |
                      **General**  |           |                **Literal**
                        ___________|           |
                        |                      |
                    ld operand, %gpr -----------           |   gpr <= operand
                ld
                |
                |
                v  I            II            III           IV
                1001 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                MMMM==0b0010: gpr[A]<=mem32[gpr[B]+gpr[C]+D];
            */

            int offset;

            if (symbol_table[opr_src.symbol]->defined)
            {
                offset = symbol_table[opr_src.symbol]->value - location_counter - 4;
            }
            else if (curr_section->symbol_pool[opr_src.symbol] == EMPTY)
            {
                /*
                           index reg_dst
                                   |___
                                      |
                                      V
                   XX XX XX XX ... 92 RF 0? ??
                                   0  1  2  3
                                   ^
                                   |
                      _____________|
                      |
                    location_counter points here at the moment

                    This doesn't literally mean offset 0 from the beginning of
                    this section, it means whichever address location_counter
                    points to, it's the 0th byte, 1st byte, 2nd byte and 3rd
                    byte from that address.

                    Therefore, since we want to patch from the 2nd byte, we
                    must say:

                        location_counter + 2

                           index reg_dst
                                   |___
                                      |
                                      V
                   XX XX XX XX ... 92 RF 0? ??
                                   0  1  2  3
                                         ^
                                         |
                                   ______|
                                   |
                    which is "patch_address" in Forward_Reference_Table.

                */

                offset = 0; // 0x0000

                // Make FRT and put new_flink at the head of the list
                Forward_Reference_Table* new_flink =
                        new Forward_Reference_Table(location_counter + 2, // patch_address
                                                    -location_counter-4,  // FRT_addend
                                                    curr_section->name);  // in_section

                new_flink->next = symbol_table[opr_src.symbol]->flink_head;
                symbol_table[opr_src.symbol]->flink_head = new_flink;

            }
            else
            {
                offset = curr_section->symbol_pool[opr_src.symbol] - location_counter - 4;
            }

            uint8_t op_code = 0x09;
            uint8_t mode    = 0x02;

            uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode   & 0x0F);
            uint8_t second_byte = ((reg_dst << 4) & 0xF0) | (PC_IDX & 0x0F);
            uint8_t third_byte  = ((UNUSED  << 4) & 0xF0) | ((offset >> 8) & 0x0F);
            uint8_t fourth_byte = offset & 0xFF;

            
            curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

            location_counter += ONE_INSTRUCTION_SIZE; // 4

            break;
        }



        case MEM_LIT:
        {
            /* --printing-- */
            // std::cout << " (Mode: MEM_LIT, src:[literal] = [" << opr_src.literal << "]";

            if (fits_in_12_bits(opr_src.literal))
            {
                /*
                    0xABC can INDEED fit in 12 bits.

                                          **Usage**
                                       ld 0xABC, %r1
                                          ~~~~~~  ~~~~
                                             ^     ^
                                   __________|     |
                                   |               |
                                   |           ____|
                                   |           |
                      **General**  |           |                **Literal**
                        ___________|           |
                        |                      |
                    ld operand, %gpr -----------           |   gpr <= operand

                    ld
                    |
                    |
                    v  I            II            III           IV
                    1001 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                    MMMM==0b0010: gpr[A]<=mem32[gpr[B]+gpr[C]+D];
                */
                uint8_t op_code = 0x09;
                uint8_t mode    = 0x02;

                uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode   & 0x0F);
                uint8_t second_byte = ((reg_dst << 4) & 0xF0) | (UNUSED & 0x0F);
                uint8_t third_byte  = ((UNUSED  << 4) & 0xF0) | ((opr_src.literal >> 8) & 0x0F);
                uint8_t fourth_byte = opr_src.literal & 0xFF;

                curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

                location_counter += ONE_INSTRUCTION_SIZE; // 4
            }
            else
            {

                if ( ! curr_section->exists_in_literal_pool(opr_src.literal))
                    curr_section->literal_pool.insert( {opr_src.literal, -1} );

                /*

                                      **Usage**
                                   ld 0xAABBCCDD, %r3
                                      ~~~~~~~~~~~  ~~~~
                                          ^
                                          |
                                __________|
                                |
                            0xAABBCCDD cannot fit in 4B alongside op_code and
                            mode, therefore it will be in the literal_pool of
                            this section, immediately after the entire content
                            of this current section.

                            It will become this: (%r15 is pc)
                            (0xDDD is an offset from current PC to value that
                            is stored immediately at the end of the section)

                                   ld [%r15 + 0xDDD], %r3
                                      ~~~~~~~~~~~~~~  ~~~
                                           ^           ^
                               ____________|     ______|
                               |                 |
                               |           ______|
                               |           |
                  **General**  |           |                **Literal**
                    ___________|           |
                    |                      |
                ld operand, %gpr -----------           |   gpr <= operand


                    ld
                    |
                    |
                    v  I            II            III           IV
                    1001 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                    MMMM==0b0010: gpr[A]<=mem32[gpr[B]+gpr[C]+D];
                */

                int offset;

                if (curr_section->literal_pool[opr_src.literal] == EMPTY)
                {
                    /*
                               index reg_dst 
                                       |___  
                                          |  
                                          V  
                       XX XX XX XX ... 92 RF 0? ??
                                       0  1  2  3
                                       ^
                                       |
                          _____________|
                          |
                        location_counter points here at the moment

                        This doesn't literally mean offset 0 from the beginning
                        of this section, it means whichever address
                        location_counter points to, it's the 0th byte, 1st
                        byte, 2nd byte and 3rd byte from that address.

                        Therefore, since we want to patch from the 2nd byte, we
                        must say:

                            location_counter + 2


                               index reg_dst 
                                       |___  
                                          |  
                                          V  
                       XX XX XX XX ... 92 RF 0? ??
                                       0  1  2  3
                                             ^
                                             |
                                       ______|
                                       |
                        which is "patch_address" in Forward_Reference_Table.

                    */

                    offset = 0; // 0x0000

                    // Make FRT and put new_flink at the head of the list
                    Forward_Reference_Table* new_flink =
                            new Forward_Reference_Table(location_counter + 2, // patch_address
                                                        -location_counter-4,  // FRT_addend
                                                        curr_section->name);  // in_section

                    // If it doesn't exist, create [literal, nullptr] entry
                    if (
                        umap_literals_FRTList.find(opr_src.literal)
                        == 
                        umap_literals_FRTList.end()
                       )
                    {
                        umap_literals_FRTList.insert( {opr_src.literal, nullptr} );
                    }

                    // Becomes "head" of the FRTList for that literal
                    new_flink->next = umap_literals_FRTList[opr_src.literal];
                    umap_literals_FRTList[opr_src.literal] = new_flink;
                }
                else
                {
                    offset = curr_section->literal_pool[opr_src.literal] - location_counter - 4;
                }

                uint8_t op_code = 0x09;
                uint8_t mode    = 0x02;

                uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode   & 0x0F);
                uint8_t second_byte = ((reg_dst << 4) & 0xF0) | (PC_IDX & 0x0F);
                uint8_t third_byte  = ((UNUSED  << 4) & 0xF0) | ((offset >> 8) & 0x0F);
                uint8_t fourth_byte = offset & 0xFF;

                curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

                /*
                                      **Usage**
                                   ld [%r1], %r1        (Same registers)
                                      ~~~~~  ~~~~
                                       ^     ^
                               ________|     |
                               |             |
                               |           __|
                               |           |
                  **General**  |           |                **Literal**
                    ___________|           |
                    |                      |
                ld operand, %gpr -----------           |   gpr <= operand


                    ld
                    |
                    |
                    v  I            II            III           IV
                    1001 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                    MMMM==0b0010: gpr[A]<=mem32[gpr[B]+gpr[C]+D];
                */

                first_byte  = ((op_code << 4) & 0xF0) | (mode    & 0x0F);
                second_byte = ((reg_dst << 4) & 0xF0) | (reg_dst & 0x0F);
                third_byte  = UNUSED;
                fourth_byte = UNUSED;

                curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

                // YOU MUST INCREMENT LOCATION COUNTER BY TWOO(!!!) INSTRUCTIONS' SIZE.
                location_counter += 2 * ONE_INSTRUCTION_SIZE; // 2 * 4 = 8
            }

            break;
        }

        case MEM_SYM:
        {
            /* --printing-- */
            // std::cout << " (Mode: MEM_SYM, src:[symbol] = [" << opr_src.symbol << "]";


            /* New Symbol in symbol_table */
            if ( ! exists_in_symbol_table(opr_src.symbol))
            {
                symbol_table[opr_src.symbol] = new Symbol_Table_Entry(false,  // global
                                                                      false); // defined
            }

            /* New Symbol in symbol_pool  */
            if ( ! curr_section->exists_in_symbol_pool(opr_src.symbol) && 
                 ! symbol_table[opr_src.symbol]->defined) // If it's defined don't create
            {
                curr_section->symbol_pool.insert( {opr_src.symbol, -1} );
            }


            /*
                                      **Usage**
                                   ld some_symbol, %r3
                                      ~~~~~~~~~~~  ~~~~
                                          ^
                                __________|
                                |
                            some_symbol's value will be at the symbol_pool,
                            after the entire content of this current section
                            and after the literal_pool.

                            It will become this: (%r15 is pc)
                            (0xDDD is an offset from current PC to value that
                            is stored at the end of the section, after the
                            literal_pool)

                                   ld [%r15 + 0xDDD], %r3
                                      ~~~~~~~~~~~~~~  ~~~
                                           ^           ^
                               ____________|     ______|
                               |                 |
                               |           ______|
                               |           |
                  **General**  |           |                **Literal**
                    ___________|           |
                    |                      |
                ld operand, %gpr -----------           |   gpr <= operand


                ld
                |
                |
                v  I            II            III           IV
                1001 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                MMMM==0b0010: gpr[A]<=mem32[gpr[B]+gpr[C]+D];
            */

            // regA = [pc + offset_to_literal_in_symbol_literals]
            int offset;

            if (symbol_table[opr_src.symbol]->defined)
            {
                offset = symbol_table[opr_src.symbol]->value - location_counter - 4;
            }
            else if (curr_section->symbol_pool[opr_src.symbol] == EMPTY)
            {
                /*
                           index reg_dst
                                   |___
                                      |
                                      V
                   XX XX XX XX ... 92 RF 0? ??
                                   0  1  2  3
                                   ^
                                   |
                      _____________|
                      |
                    location_counter points here at the moment

                    This doesn't literally mean offset 0 from the beginning of
                    this section, it means whichever address location_counter
                    points to, it's the 0th byte, 1st byte, 2nd byte and 3rd
                    byte from that address.

                    Therefore, since we want to patch from the 2nd byte, we
                    must say:

                        location_counter + 2

                           index reg_dst
                                   |___
                                      |
                                      V
                   XX XX XX XX ... 92 RF 0? ??
                                   0  1  2  3
                                         ^
                                         |
                                   ______|
                                   |
                    which is "patch_address" in Forward_Reference_Table.

                */

                offset = 0; // 0x0000

                // Make FRT and put new_flink at the head of the list
                Forward_Reference_Table* new_flink =
                        new Forward_Reference_Table(location_counter + 2, // patch_address
                                                    -location_counter-4,  // FRT_addend
                                                    curr_section->name);  // in_section

                new_flink->next = symbol_table[opr_src.symbol]->flink_head;
                symbol_table[opr_src.symbol]->flink_head = new_flink;

            }
            else
                offset = curr_section->symbol_pool[opr_src.symbol] - location_counter - 4;

            uint8_t op_code = 0x09;
            uint8_t mode    = 0x02;

            uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode   & 0x0F);
            uint8_t second_byte = ((reg_dst << 4) & 0xF0) | (PC_IDX & 0x0F);
            uint8_t third_byte  = ((UNUSED  << 4) & 0xF0) | ((offset >> 8) & 0x0F);
            uint8_t fourth_byte = offset & 0xFF;

            curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte}); // ld lele, %r7

            /*

                                      **Usage**
                                   ld [%r1], %r1        (Same registers)
                                      ~~~~~  ~~~~
                                       ^     ^
                               ________|     |
                               |             |
                               |           __|
                               |           |
                  **General**  |           |                **Literal**
                    ___________|           |
                    |                      |
                ld operand, %gpr -----------           |   gpr <= operand


                ld
                |
                |
                v  I            II            III           IV
                1001 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                MMMM==0b0010: gpr[A]<=mem32[gpr[B]+gpr[C]+D];
            */

            // regA = mem32[regA]
            first_byte  = ((op_code << 4) & 0xF0) | (mode    & 0x0F);
            second_byte = ((reg_dst << 4) & 0xF0) | (reg_dst & 0x0F);
            third_byte  = UNUSED;
            fourth_byte = UNUSED;


            curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

            // YOU MUST INCREMENT LOCATION COUNTER BY TWOO(!!!) INSTRUCTIONS' SIZE.
            location_counter += 2 * ONE_INSTRUCTION_SIZE; // 2 * 4 = 8


            break;
        }




        case REG:
        {
            /* --printing-- */
            // std::cout << " (Mode: REG, src:%reg = " << opr_src.reg;

            /*
                                      **Usage**
                                   ld %r1, %r3
                                      ~~~  ~~~~
                                       ^     ^
                               ________|     |
                               |             |
                               |           __|
                               |           |
                  **General**  |           |                **Literal**
                    ___________|           |
                    |                      |
                ld operand, %gpr -----------           |   gpr <= operand


               ld
                |
                |
                v  I            II            III           IV
               1001 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

               MMMM==0b0001: gpr[A]<=gpr[B]+D;

             */

            uint8_t op_code = 0x09;
            uint8_t mode    = 0x01;

            uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode        & 0x0F);
            uint8_t second_byte = ((reg_dst << 4) & 0xF0) | (opr_src.reg & 0x0F);
            uint8_t third_byte  = UNUSED;
            uint8_t fourth_byte = UNUSED;

            curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

            location_counter += ONE_INSTRUCTION_SIZE; // 4

            break;
        }


        case MEM_REG:
        {
            /* --printing-- */
            // std::cout << " (Mode: MEM_REG, src:[%reg] = [" << opr_src.reg << "]";

            /*
                                      **Usage**
                                   ld [%r1], %r3
                                      ~~~~  ~~~~
                                       ^     ^
                               ________|     |
                               |             |
                               |           __|
                               |           |
                  **General**  |           |                **Literal**
                    ___________|           |
                    |                      |
                ld operand, %gpr -----------           |   gpr <= operand

                ld
                |
                |
                v  I            II            III           IV
                1001 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                MMMM==0b0010: gpr[A]<=mem32[gpr[B]+gpr[C]+D];
            */
            uint8_t op_code = 0x09;
            uint8_t mode    = 0x02;

            uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode        & 0x0F);
            uint8_t second_byte = ((reg_dst << 4) & 0xF0) | (opr_src.reg & 0x0F);
            uint8_t third_byte  = UNUSED;
            uint8_t fourth_byte = UNUSED;


            curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

            location_counter += ONE_INSTRUCTION_SIZE; // 4

            break;
        }





        case MEM_REG_PLUS_LIT:
        {
            /* --printing-- */
            // std::cout << "(Mode: MEM_REG_PLUS_LIT, src:[%reg + literal] = [" << opr_src.reg << " + " << opr_src.literal << "]";


            /*
                                      **Usage**
                                   ld [%r1 + 0xDDD], %r3
                                      ~~~~~~~~~~~~~  ~~~~
                                             ^         ^
                               ______________|         |
                               |                       |
                               |           ____________|
                               |           |
                  **General**  |           |                **Literal**
                    ___________|           |
                    |                      |
                ld operand, %gpr -----------           |   gpr <= operand


                ld
                |
                |
                v  I            II            III           IV
                1001 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                MMMM==0b0010: gpr[A]<=mem32[gpr[B]+gpr[C]+D];
            */

            /* --printing-- */
            // std::cout << "\n\tInstr: ld, Mode: MEM_REG_PLUS_LIT, src:[%reg + literal] = [r"
            //           << opr_src.reg
            //           << " + "
            //           << opr_src.literal
            //           << "]";

            if ( ! fits_in_12_bits(opr_src.literal))
            {
                std::cout << "\n\n\t\t"
                          << "Literal: "
                          << opr_src.literal
                          << " is greater than 12 bits!"
                          << "\n";

                printf("This literal is: %d, in hexa: 0x%x\n\n", opr_src.literal, opr_src.literal);

                exit(-1);
            }

            uint8_t op_code = 0x09;
            uint8_t mode    = 0x02;

            uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode        & 0x0F);
            uint8_t second_byte = ((reg_dst << 4) & 0xF0) | (opr_src.reg & 0x0F);
            uint8_t third_byte  = ((UNUSED  << 4) & 0xF0) | ((opr_src.literal >> 8) & 0x0F);
            uint8_t fourth_byte = opr_src.literal & 0xFF;

            curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

            location_counter += ONE_INSTRUCTION_SIZE; // 4

            break;
        }


        case MEM_REG_PLUS_SYM:
        {
            cout << "\n\t========================"
                 << "\n\t=== Assembler ERROR: ==="
                 << "\n\t========================"
                 << "\n\tIn this syntax addressing mode of instruction \'ld\' "
                 << "value of symbol \""
                 << opr_src.symbol
                 << "\""
                 << " must be known at the moment of assembling "
                 << "instruction!"
                 << "\n";

            exit(-1);

            // /*
            //     ld
            //     |
            //     |
            //     v  I            II            III           IV
            //     1001 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

            //     MMMM==0b0010: gpr[A]<=mem32[gpr[B]+gpr[C]+D];
            // */

            // uint8_t op_code = 0x09;
            // uint8_t mode    = 0x02;

            // uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode        & 0x0F);
            // uint8_t second_byte = ((reg_dst << 4) & 0xF0) | (opr_src.reg & 0x0F);
            // uint8_t third_byte  = ((UNUSED  << 4) & 0xF0) | ((symbol_table[opr_src.symbol]->value >> 8) & 0x0F);
            // uint8_t fourth_byte = symbol_table[opr_src.symbol]->value & 0xFF;

            // curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

            // location_counter += ONE_INSTRUCTION_SIZE; // 4

            break;
        }
    }

    /* --printing-- */
    // std::cout << " dst:reg = " << reg_dst << ")\n";
}




/*
                                      **Usage**

                                   st %r1, 0xDDD     (fits in 12 bits)
                                              ^
                                              |
                               _______________|
                               |
                            0xDDD can INDEED fit in 12 bits.
                            it becomes this:

                                   st %r1, [0xDDD]
                                      ~~~  ~~~~~~~
                                       ^      ^
                                       |      |
                               ________|      |
                               |           ___|
                               |           |
                  **General**  |           |                **Literal**
                    ___________|           |
                    |                      |
                st %gpr, operand -----------           |   operand <= gpr
*/
void Assembler::instr_st(uint32_t reg_src, Operand opr_dst)
{
    switch (opr_dst.addr_mode)
    {
        case LIT:
        {
            cout << "\n\t========================"
                 << "\n\t=== Assembler ERROR: ==="
                 << "\n\t========================"
                 << "\n\tImpossible to use \'st\' instruction "
                 << " with literal."
                 << "\n\t Cannot store to literal!"
                 << "\n";

                exit(-1);



            break;
        }



        case SYM:
        {
            cout << "\n\t========================"
                 << "\n\t=== Assembler ERROR: ==="
                 << "\n\t========================"
                 << "\n\tImpossible to use \'st\' instruction "
                 << " with symbol literal."
                 << "\n\t Cannot store to symbol literal!"
                 << "\n";

            exit(-1);

            break;
        }


        case MEM_LIT:
        {
            if (fits_in_12_bits(opr_dst.literal))
            {
                /*
                                      **Usage**

                                   st %r1, 0xDDD        (fits in 12 bits)
                                              ^
                                              |
                               _______________|
                               |
                            0xDDD can INDEED fit in 12 bits.
                            it is essentially this:

                                   st  r1, [0xDDD]
                                       ~~  ~~~~~~~
                                       ^      ^
                                       |      |
                               ________|      |
                               |           ___|
                               |           |
                  **General**  |           |                **Literal**
                    ___________|           |
                    |                      |
                st %gpr, operand -----------           |   operand <= gpr


                     st
                     |
                     |
                     v  I            II            III           IV
                    1000 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD


                    MMMM==0b0000: mem32[gpr[A]+gpr[B]+D]<=gpr[C];

                */

                uint8_t op_code = 0x08;
                uint8_t mode    = 0x00;

                uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode   & 0x0F);
                uint8_t second_byte = UNUSED; // 0x00
                uint8_t third_byte  = ((reg_src << 4) & 0xF0) | ((opr_dst.literal >> 8) & 0x0F);
                uint8_t fourth_byte = opr_dst.literal & 0xFF;

                curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});
            }
            else
            {
                if ( ! curr_section->exists_in_literal_pool(opr_dst.literal))
                    curr_section->literal_pool.insert( {opr_dst.literal, -1} );

                /*

                                      **Usage**

                                   st %r1, 0xAABBCCDD
                                                 ^
                                                 |
                                _________________|
                                |
                            0xAABBCCDD cannot fit in 4B alongside op_code and
                            mode, therefore it will be in the literal_pool of
                            this section, immediately after the entire content
                            of this current section.

                            It will become this: (%r15 is pc)

                                   st %r1, [%r15 + 0xDDD]
                                      ~~~  ~~~~~~~~~~~~~~
                                       ^     ^
                                       |     |
                               ________|     |
                               |           __|
                               |           |
                  **General**  |           |                **Literal**
                    ___________|           |
                    |                      |
                st %gpr, operand -----------           |   operand <= gpr


                     st
                     |
                     |
                     v  I            II            III           IV
                    1000 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD


                            2
                    MMMM==0b0010: mem32[mem32[gpr[A]+gpr[B]+D]]<=gpr[C];

                */

                int offset;

                if (curr_section->literal_pool[opr_dst.literal] == EMPTY)
                {
                    /*
                       XX XX XX XX ... 82 F0 0? ??
                                       0  1  2  3
                                       ^
                                       |
                          _____________|
                          |
                        location_counter points here at the moment

                        This doesn't literally mean offset 0 from the beginning
                        of this section, it means whichever address
                        location_counter points to, it's the 0th byte, 1st
                        byte, 2nd byte and 3rd byte from that address.

                        Therefore, since we want to patch from the 2nd byte, we
                        must say:

                            location_counter + 2

                       XX XX XX XX ... 82 F0 0? ??
                                       0  1  2  3
                                             ^
                                             |
                                       ______|
                                       |
                        which is "patch_address" in Forward_Reference_Table.

                    */

                    offset = 0; // 0x0000

                    // Make FRT and put new_flink at the head of the list
                    Forward_Reference_Table* new_flink =
                            new Forward_Reference_Table(location_counter + 2, // patch_address
                                                        -location_counter-4,  // FRT_addend
                                                        curr_section->name);  // in_section

                    // If it doesn't exist, create [literal, nullptr] entry
                    if (
                        umap_literals_FRTList.find(opr_dst.literal)
                        == 
                        umap_literals_FRTList.end()
                       )
                    {
                        umap_literals_FRTList.insert( {opr_dst.literal, nullptr} );
                    }

                    // Becomes "head" of the FRTList for that literal
                    new_flink->next = umap_literals_FRTList[opr_dst.literal];
                    umap_literals_FRTList[opr_dst.literal] = new_flink;
                }
                else
                {
                    offset = curr_section->literal_pool[opr_dst.literal] - location_counter - 4;
                }

                uint8_t op_code = 0x08;
                uint8_t mode    = 0x02;

                uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode   & 0x0F);
                uint8_t second_byte = ((PC_IDX  << 4) & 0xF0) | (UNUSED & 0x0F);
                uint8_t third_byte  = ((reg_src << 4) & 0xF0) | ((offset >> 8) & 0x0F);
                uint8_t fourth_byte = offset & 0xFF;

                curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});
            }

            location_counter += ONE_INSTRUCTION_SIZE;

            break;
        }


        case MEM_SYM:
        {
            /* New Symbol in symbol_table */
            if ( ! exists_in_symbol_table(opr_dst.symbol))
            {
                symbol_table[opr_dst.symbol] = new Symbol_Table_Entry(false,  // global
                                                                      false); // defined
            }

            /* New Symbol in symbol_pool  */
            if ( ! curr_section->exists_in_symbol_pool(opr_dst.symbol) && 
                 ! symbol_table[opr_dst.symbol]->defined) // If it's defined don't create
            {
                curr_section->symbol_pool.insert( {opr_dst.symbol, -1} );
            }

            /*

                                      **Usage**

                                   st %r1, some_symbol
                                                 ^
                                _________________|
                                |
                            some_symbol's value will be at the symbol_pool,
                            after the entire content of this current section
                            and after the literal_pool.

                            It will become this: (%r15 is pc)

                                   st %r1, [%r15 + 0xDDD]
                                      ~~~  ~~~~~~~~~~~~~~
                                       ^     ^
                                       |     |
                               ________|     |
                               |           __|
                               |           |
                  **General**  |           |                **Literal**
                    ___________|           |
                    |                      |
                st %gpr, operand -----------           |   operand <= gpr

                 st
                 |
                 |
                 v  I            II            III           IV
                1000 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD

                        2
                MMMM==0b0010: mem32[mem32[gpr[A]+gpr[B]+D]]<=gpr[C];

            */

            int offset;

            if (symbol_table[opr_dst.symbol]->defined)
            {
                offset = symbol_table[opr_dst.symbol]->value - location_counter - 4;
            }
            else if (curr_section->symbol_pool[opr_dst.symbol] == EMPTY)
            {
                /*
                                       index reg_src
                                         ______|
                                         |
                                         V
                   XX XX XX XX ... 92 F0 R? ??
                                   0  1  2  3
                                   ^
                                   |
                      _____________|
                      |
                    location_counter points here at the moment

                    This doesn't literally mean offset 0 from the beginning of
                    this section, it means whichever address location_counter
                    points to, it's the 0th byte, 1st byte, 2nd byte and 3rd
                    byte from that address.

                    Therefore, since we want to patch from the 2nd byte, we
                    must say:

                        location_counter + 2

                                       index reg_src
                                         ______|
                                         |
                                         V
                   XX XX XX XX ... 92 F0 R? ??
                                   0  1  2  3
                                         ^
                                         |
                                   ______|
                                   |
                    which is "patch_address" in Forward_Reference_Table.

                */

                offset = 0; // 0x0000

                // Make FRT and put new_flink at the head of the list
                Forward_Reference_Table* new_flink =
                        new Forward_Reference_Table(location_counter + 2, // patch_address
                                                    -location_counter-4,  // FRT_addend
                                                    curr_section->name);  // in_section

                new_flink->next = symbol_table[opr_dst.symbol]->flink_head;
                symbol_table[opr_dst.symbol]->flink_head = new_flink;

            }
            else
                offset = curr_section->symbol_pool[opr_dst.symbol] - location_counter - 4;

            uint8_t op_code = 0x08;
            uint8_t mode    = 0x02;

            uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode   & 0x0F);
            uint8_t second_byte = ((PC_IDX  << 4) & 0xF0) | (UNUSED & 0x0F);
            uint8_t third_byte  = ((reg_src << 4) & 0xF0) | ((offset >> 8) & 0x0F);
            uint8_t fourth_byte = offset & 0xFF;

            curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

            location_counter += ONE_INSTRUCTION_SIZE;

            break;
        }



        case REG:
        {
            cout << "\n\t========================"
                 << "\n\t=== Assembler ERROR: ==="
                 << "\n\t========================"
                 << "\n\tImpossible to use \'st\' instruction "
                 << "with register value."
                 << "\n\t Cannot store to register value!"
                 << "\n";

            exit(-1);

            break;
        }

        case MEM_REG:
        {
            /*

                                      **Usage**

                                   st %r1, [%r2]
                                      ~~~  ~~~~~
                                       ^     ^
                                       |     |
                               ________|     |
                               |           __|
                               |           |
                  **General**  |           |                **Literal**
                    ___________|           |
                    |                      |
                st %gpr, operand -----------           |   operand <= gpr

                 st
                 |
                 |
                 v  I            II            III           IV
                1000 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD


                MMMM==0b0000: mem32[gpr[A]+gpr[B]+D]<=gpr[C];

            */

            uint8_t op_code = 0x08;
            uint8_t mode    = 0x00;

            uint8_t first_byte  = ((op_code     << 4) & 0xF0) | (mode   & 0x0F);
            uint8_t second_byte = ((opr_dst.reg << 4) & 0xF0) | (UNUSED & 0x0F);
            uint8_t third_byte  = ((reg_src     << 4) & 0xF0) | (UNUSED & 0x0F);
            uint8_t fourth_byte = UNUSED;

            curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

            location_counter += ONE_INSTRUCTION_SIZE;

            break;
        }


        case MEM_REG_PLUS_LIT:
        {
            if ( ! fits_in_12_bits(opr_dst.literal))
            {
                cout << "\n\t========================"
                    << "\n\t=== Assembler ERROR: ==="
                    << "\n\t========================"
                    << "\n\tWhen using instruction: st %gpr, [%grp + lit]"
                    << "\n\tLiteral \"lit\" MUST fit in 12 bits!"
                    << "\n\tCurrent \"lit\" value is: "
                    << opr_dst.literal
                    << "\n";

                exit(-1);

            }

            /*

                                      **Usage**

                                   st %r1, [%r2 + 0x1EA]
                                      ~~~  ~~~~~~~~~~~~~
                                       ^         ^
                                       |         |
                               ________|         |
                               |           ______|
                               |           |
                  **General**  |           |                **Literal**
                    ___________|           |
                    |                      |
                st %gpr, operand -----------           |   operand <= gpr

                 st
                 |
                 |
                 v  I            II            III           IV
                1000 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD


                MMMM==0b0000: mem32[gpr[A]+gpr[B]+D]<=gpr[C];

            */

            uint8_t op_code = 0x08;
            uint8_t mode    = 0x00;

            uint8_t first_byte  = ((op_code     << 4) & 0xF0) | (mode            & 0x0F);
            uint8_t second_byte = ((opr_dst.reg << 4) & 0xF0) | (UNUSED          & 0x0F);
            uint8_t third_byte  = ((reg_src     << 4) & 0xF0) | (opr_dst.literal & 0x0F);
            uint8_t fourth_byte = opr_dst.literal & 0xFF;

            curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

            location_counter += ONE_INSTRUCTION_SIZE;

            break;
        }

        case MEM_REG_PLUS_SYM:
        {
            cout << "\n\t========================"
                 << "\n\t=== Assembler ERROR: ==="
                 << "\n\t========================"
                 << "\n\tIn this syntax addressing mode of instruction \'st\' "
                 << "value of symbol \""
                 << opr_dst.symbol
                 << "\" "
                 << "must be known at the moment of assembling "
                 << "the instruction!"
                 << "\n";

            exit(-1);

            break;
        }
    }

    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_ST\n";
}


void Assembler::instr_csrrd(uint32_t reg_dst, uint32_t csr)
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_CSSRD\n";

    /*

                              **Usage**

                           csrrd %cause, %r1



          **General**                               **Literal**

        csrrd %csr, %gpr                       |   gpr <= csr



        csrrd
        |
        |
        v  I            II            III           IV
        1001 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD


        MMMM==0b0000: gpr[A]<=csr[B];
    */

    uint8_t op_code = 0x09;
    uint8_t mode    = 0x00;

    uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode & 0x0F);
    uint8_t second_byte = ((reg_dst << 4) & 0xF0) | (csr  & 0x0F);
    uint8_t third_byte  = UNUSED;
    uint8_t fourth_byte = UNUSED;

    curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

    location_counter += ONE_INSTRUCTION_SIZE;
}


void Assembler::instr_csrwr(uint32_t reg_src, uint32_t csr)
{
    /* --printing-- */
    // std::cout << "\n\t" << "INSTR_CSSWR\n";

    /*
                              **Usage**

                            csrwr %r1, %cause




          **General**                               **Literal**

        csrwr %gpr, %csr                       |     csr <= gpr;


        csrwr
         |
         |
         v  I            II            III           IV
        1001 MMMM  |  AAAA BBBB  |  CCCC DDDD  |  DDDD DDDD


        MMMM==0b0100: csr[A]<=gpr[B];
    */

    uint8_t op_code = 0x09;
    uint8_t mode    = 0x04;

    uint8_t first_byte  = ((op_code << 4) & 0xF0) | (mode    & 0x0F);
    uint8_t second_byte = ((csr     << 4) & 0xF0) | (reg_src & 0x0F);
    uint8_t third_byte  = UNUSED;
    uint8_t fourth_byte = UNUSED;

    curr_section->embed_bytes({first_byte, second_byte, third_byte, fourth_byte});

    location_counter += ONE_INSTRUCTION_SIZE;
}
