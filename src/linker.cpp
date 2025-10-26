#include <iostream>
#include <fstream>
#include <iomanip>
#include <regex>
#include <cstring>

// Personal
#include "../inc/linker.hpp"

using namespace std;

int main(int argc, char *argv[])
{
    const char* output_hex_file_name = "";
    vector<string> names_of_input_object_files;

    /* Map is a Red-Black Tree, that way the elements are ORDERED (ascending)! */
    map<uint32_t, string> place_demands; // Has to be MAP, not UNORDERED_MAP

    regex pattern(R"(^-place=(.*?)@(0x[0-9a-fA-F]+)$)");

    for (int i = 1; i < argc; i++)
    {
        if (std::strcmp(argv[i], "-hex") == 0) // If it matches
        {
            Linker::getInstance().set_hex_option_ON();
        }
        else if (std::strcmp(argv[i], "-o") == 0) // If it matches
        {
            Linker::getInstance().set_out_option_ON();
            output_hex_file_name = argv[++i];
        }
        else
        {
            std::string curr_arg(argv[i]); // Has to be a non rvalue

            std::smatch captures_from_regex;
            if (std::regex_match(curr_arg, captures_from_regex, pattern))
            {
                std::string section_name = captures_from_regex[1];
                uint32_t address         = std::stoul(captures_from_regex[2], nullptr, 16);

                place_demands[address]   = section_name;
            }
            else
            {
                names_of_input_object_files.push_back(argv[i]);
            }
        }
    }


    Linker::getInstance().check_presence_of_mandatory_options(); // Mandatory


    /********************/
    /*** Linker's Job ***/
    /********************/

    /* Fill */
    Linker::getInstance().fill_structures_from_object_files(names_of_input_object_files);

/* --printing-- */
// Linker::getInstance().print_all_sections();
// Linker::getInstance().print_symbol_table();

    /* Arrange */
    Linker::getInstance().arrange_locations_of_sections(place_demands,
                                                        names_of_input_object_files);


/* --printing-- */
// std::cout << "~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~"
//           << "~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~"
//           << "~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~";
// 
// Linker::getInstance().print_all_arranged_sections();
// Linker::getInstance().print_symbol_table();


    /* Resolve */
    Linker::getInstance().resolve_final_values_of_symbols_in_symbol_table();
    Linker::getInstance().resolve_relocation_entries();

/* --printing-- */
// std::cout << "&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&"
//           << "&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&"
//           << "&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&";
// 
// Linker::getInstance().print_all_arranged_sections();
// Linker::getInstance().print_symbol_table();


    /* Output */
    Linker::getInstance().create_hex_file(output_hex_file_name);

    return 0;
}


Linker::~Linker()
{
    // Empty
}

/* ======================================================================= */
/* ==========================   READ HELPERS   =========================== */
/* ======================================================================= */

void Linker::set_hex_option_ON()
{
    option_hex_ON = true;
}

void Linker::set_out_option_ON()
{
    option_out_ON = true;
}

void Linker::check_presence_of_mandatory_options()
{
    if ( ! option_hex_ON)
    {
        cout << "\n\t====================="
             << "\n\t=== Linker ERROR: ==="
             << "\n\t====================="
             << "\n\t\t"
             << "You MUST use a \"-hex\" option!"
             << "\n";

        exit(-1);
    }

    if ( ! option_out_ON)
    {
        cout << "\n\t====================="
             << "\n\t=== Linker ERROR: ==="
             << "\n\t====================="
             << "\n\t\t"
             << "You MUST use an \"-o <output_hex_file_name>\" option!"
             << "\n";

        exit(-1);
    }
}



/* ========================================================================= */
/* =============================   HELPERS   =============================== */
/* ========================================================================= */

bool Linker::exists_in_symbol_table(std::string& name)
{
    return symbol_table.find(name) != symbol_table.end();
}

void Linker::insert_to_symbol_table(std::string& name, Symbol_Table_Entry* symbol_entry)
{
    if (exists_in_symbol_table(name))
    {
        if (symbol_entry->defined)
        {

            if (symbol_table[name]->defined)
            {
                cout << "\n\t====================="
                     << "\n\t=== Linker ERROR: ==="
                     << "\n\t====================="
                     << "\n\t\t"
                     << "Multiple definitions of symbol: \""
                     << name
                     << "\""
                     << "\n";

                exit(-1);
            }
            else
            {
                symbol_table[name]->value      = symbol_entry->value;
                symbol_table[name]->in_section = symbol_entry->in_section;
                symbol_table[name]->defined    = symbol_entry->defined; // true
                symbol_table[name]->from_file  = symbol_entry->from_file;
            }

        }

        // else it means that it's another "name 0 UND NOT_defined" and we
        // don't have to add it again. It would be redundant.
    }
    else
    {
        /* Insert to Symbol Table */
        symbol_table.insert({name, symbol_entry});
    }
}


std::vector<uint8_t>
Linker::parse_bytes(const std::string& line)
{
    std::vector<uint8_t> vec_bytes;

    /* Parse it using std::istringstream. It ignores ' ', '\t', '\n' */
    std::istringstream input_str_stream(line);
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



std::string Linker::format_byte(uint8_t byte)
{
    std::ostringstream out;

    out << std::setfill('0')
        << std::setw(2)
        << std::hex
        << static_cast<int>(byte)
        << " ";

    return out.str();
}


vector<pair<string, Section_Table_Entry*>>
Linker::get_vector_of_sorted_arranged_sections_by_location_ascending ()
{
    // Copy elements to a vector
    std::vector<std::pair<std::string, Section_Table_Entry*>> vec(arranged_sections.begin(),
                                                                  arranged_sections.end());

    std::sort(vec.begin(), vec.end(), [](const pair<string, Section_Table_Entry*>& a,
                                         const pair<string, Section_Table_Entry*>& b)
    {
        return a.second->location < b.second->location;
    });

    return vec;
}


/* ======================================================================== */
/* ============================   SCANNERS   ============================== */
/* ======================================================================== */

void Linker::scan_for_UND_symbols()
{
    std::vector<string> unresolved_symbols;

    for (auto& name_and_entry : symbol_table)
    {
        const string         name  = name_and_entry.first;
        Symbol_Table_Entry*  entry = name_and_entry.second;

        if (entry->in_section == "UND" || ! entry->defined)
            unresolved_symbols.push_back(name); // Push all unresolved symbols
    }

    if (unresolved_symbols.size() == 1)
    {
        cout << "\n\t====================="
             << "\n\t=== Linker ERROR: ==="
             << "\n\t====================="
             << "\n\t\t"
             << "Even after the Linking process, Symbol:"
             << "\n\n\t\t \""
             << unresolved_symbols[0]
             << "\" "
             << "is still UNDEFINED!"
             << "\n\n";

        exit(-1);
    }
    if (unresolved_symbols.size() > 1)
    {
        cout << "\n\t====================="
             << "\n\t=== Linker ERROR: ==="
             << "\n\t====================="
             << "\n\t\t"
             << "Even after the Linking process, Symbols:"
             << "\n\n\t\t[";

        for (int i = 0; i < unresolved_symbols.size(); i++)
        {
            cout << "\"" << unresolved_symbols[i] << "\"";

            if (i < unresolved_symbols.size()-1)
                std::cout << ", ";
        }

        cout << "] are still UNDEFINED!"
             << "\n\n";

        exit(-1);
    }
}

// This is only used in "arrange_at_specified_location" function
void Linker::check_for_overlap (const uint32_t& demanded_location, const string& section_name)
{
    if (location_counter > demanded_location)
    {
        cout << "\n\t====================="
             << "\n\t=== Linker ERROR: ==="
             << "\n\t====================="
             << "\n\t\t"
             << "Linker wasn't able to place section: \""
             << section_name
             << "\" at desired location."
             << "\n\t\tIt OVERLAPS with section \""
             << earlier_section_with_specified_location
             << "\""
             << "\n";

        exit(-1);
    }
}



bool Linker::object_file_includes_section (string object_file_name, string section_name)
{
    for (auto& section_entry : umap_file_sections[object_file_name])
    {
        if (section_entry->name == section_name)
            return true;
    }

    return false;
}


Section_Table_Entry*
Linker::from_file_get_section (string object_file_name, string section_name)
{
    /* Return a section if it exists in specified object_file */
    for (auto& section_entry : umap_file_sections[object_file_name])
    {
        if (section_entry->name == section_name)
            return section_entry;
    }

    return nullptr;
}



void
Linker::check_if_it_fits (const uint32_t& section_length, const string& section_name)
{
    if (static_cast<uint64_t>(location_counter + section_length) > LAST_ADDRESS)
    {
        cout << "\n\t====================="
             << "\n\t=== Linker ERROR: ==="
             << "\n\t====================="
             << "\n\t\t"
             << "Linker wasn't able to place section: \""
             << section_name
             << "\" at desired location."
             << "\n\t\tIt can't FIT in memory starting at that address!"
             << "\n";

        exit(-1);
    }
}



/* ========================================================================= */
/* =============================   PRINTERS   ============================== */
/* ========================================================================= */



void
Linker::print_relocations(Section_Table_Entry* section_entry)
{
    std::cout << "\n\t\t----------------------------------------------------"
              << "\n\t\t-------------------- RELOCATIONS -------------------"
              << "\n\t\t----------------------------------------------------";

    std::cout << std::left     << "\n\t\t"
              << std::setw(15) << "Offset"
              << std::setw(15) << "type"
              << std::setw(15) << "symbol"
              << std::setw(15) << "addend";


    for (const auto& relocation_entry : section_entry->relocations)
    {
        std::cout << std::left     << "\n\t\t"
                  << std::setw(15) << relocation_entry->offset
                  << std::setw(15) << (relocation_entry->type == 0 ? "R_GLOB_UND" : "R_LOC")
                  << std::setw(15) << relocation_entry->symbol
                  << std::setw(15) << relocation_entry->addend;
    }

    std::cout << "\n";
}


void
Linker::print_data(Section_Table_Entry* section_entry)
{
    std::cout << "\n\t\t-------------------------------"
              << "\n\t\t------------ DATA -------------"
              << "\n\t\t-------------------------------";

    std::cout << "\n\t\t"; // Initial alignment

    const uint8_t group_size  = 4;
    const uint8_t line_groups = 4;
    uint8_t count = 0;

    // for (int i = 0; i < curr_section->data.size(); i++) // w/o pools
    for (int i = 0; i < section_entry->length; i++)
    {
        std::cout << format_byte(section_entry->data[i]);

        if (count == 7)
        {
            count = 0;
            std::cout << "\n\t\t";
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



void
Linker::print_section_entry (Section_Table_Entry* section_entry)
{
    std::cout << "\n\t======================================================"
              << "\n\t=================== SECTION ENTRY ===================="
              <<  " for section: " << section_entry->name
              << "\n\t======================================================";

    /* Print basic Information */
    std::cout << std::left     << "\n\t"
              << std::setw(15) << "Name"
              << std::setw(15) << "Length"
              << std::setw(15) << "Location"
              << std::setw(15) << "Arranged";

    std::cout << std::left     << "\n\t"
              << std::setw(15) << section_entry->name
              << std::setw(15) << section_entry->length
              << std::setw(15) << std::hex << section_entry->location
              << std::setw(15) << (section_entry->arranged ? "Yes" : "No")
              << std::dec
              << "\n";

    /* Print Data */
    print_data(section_entry);

    /* Print Relocations */
    print_relocations(section_entry);

    std::cout << "\n\t~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~"
              << "~~~~~~~~~~~~~~~~~~~~\n\n";
}


void
Linker::print_symbol_table()
{

    std::cout << "\n\t$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$"
              << "\n\t$$$$$$$$$$$$$$$$$$$$$$$$$$$ SYMBOL TABLE $$$$$$$$$$$$$$$$$$$$$$$$$$$$"
              << "\n\t$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$";

    std::cout << std::left     << "\n\t"
              << std::setw(15) << "Symbol"
              << std::setw(15) << "value"
              << std::setw(15) << "in_section"
              << std::setw(15) << "defined"
              << std::setw(15) << "from_file";

    for (auto& name_and_entry : symbol_table)
    {
        const std::string    name  = name_and_entry.first;
        Symbol_Table_Entry*  entry = name_and_entry.second;

        std::cout << std::left     << "\n\t"
                  << std::setw(15) <<  name
                  << std::setw(15) <<  std::hex << entry->value << std::dec
                  << std::setw(15) <<  entry->in_section
                  << std::setw(15) << (entry->defined ? "Yes" : "/")
                  << std::setw(15) <<  entry->from_file;
    }

    std::cout << "\n\n";
}


void Linker::print_all_sections()
{
    for (const auto& name_and_entry : umap_file_sections)
    {
        const std::string&                       symbol_name      = name_and_entry.first;
        const std::vector<Section_Table_Entry*>& present_sections = name_and_entry.second;

        for (int j = 0; j < present_sections.size(); j++)
        {
            print_section_entry(present_sections[j]);
        }
    }

}


void Linker::print_all_arranged_sections()
{

    std::vector<pair<string, Section_Table_Entry*>> sorted_arranged_sections
                = get_vector_of_sorted_arranged_sections_by_location_ascending();

    for (auto& pair : sorted_arranged_sections)
    {
        Section_Table_Entry* arranged_section_entry = pair.second;

        print_section_entry(arranged_section_entry);
    }


    // for (auto& name_and_entry : arranged_sections)
    // {
    //     // std::string           name                   = name_and_entry.first;
    //     Section_Table_Entry*& arranged_section_entry = name_and_entry.second;

    //     print_section_entry(arranged_section_entry);
    // }

}


/* ========================================================================= */
/* ===============================   FILL   ================================ */
/* ========================================================================= */

void Linker::fill_structures_from_object_files(vector<string> names_of_input_object_files)
{
    for (const std::string& name_of_object_file : names_of_input_object_files)
    {
        std::string line;

        std::ifstream object_file(name_of_object_file); // Read from object file

        if ( ! object_file.is_open())
        {
            cout << "\n\t====================="
                 << "\n\t=== Linker ERROR: ==="
                 << "\n\t====================="
                 << "\n\t\t"
                 << "ERROR opening object file: "
                 << name_of_object_file
                 << "\n";

            exit(-1);
        }

        std::vector<Section_Table_Entry*> present_sections;

        /*********************/
        /*** Parse Section ***/ // TODO: move to another function
        /*********************/
        while (std::getline(object_file, line)) // Read
        {
            if (line == "----- SYMBOL TABLE ----- [sym val sec def]")
                break;

            Section_Table_Entry* section_table_entry = new Section_Table_Entry();


            /* Name of section */
            section_table_entry->name = line; // Store

            /* Length of section */
            std::getline(object_file, line);                // Read
            section_table_entry->length = std::stoul(line); // Store

            /* Data of section */
            std::getline(object_file, line);                // Read
            section_table_entry->data = parse_bytes(line);  // Store

            /* Relocation/s of section */
            std::getline(object_file, line); // Read

            if (line != "--- RELOCATIONS --- [offset type symbol addend]")
            {
                cout << "\n\t====================="
                    << "\n\t=== Linker ERROR: ==="
                    << "\n\t====================="
                    << "\n\t\t"
                    << "ERROR Parsing object file :"
                    << name_of_object_file
                    << "\n\t\tAfter bytes, there must be written: "
                    << "--- RELOCATIONS --- [offset type symbol addend]"
                    << "\n";

                exit(-1);
            }

            std::getline(object_file, line); // Read
            while (line != "==============================")
            {
                Relocation_Table_Entry* relocation_table_entry = new Relocation_Table_Entry();
                std::stringstream relocation_entry_str_stream(line);

                /* Store in Relocation Entry */
                relocation_entry_str_stream >> relocation_table_entry->offset
                                            >> relocation_table_entry->type
                                            >> relocation_table_entry->symbol
                                            >> relocation_table_entry->addend;

                // Since "uint8_t" is "unsigned char" it gets either '0' or '1'
                // as characters, values: 48 and 49, respectively
                relocation_table_entry->type -= '0';

                /* Store in section's relocations */
                section_table_entry->relocations.push_back(relocation_table_entry);


                /* Read next line */
                std::getline(object_file, line);
            }

            if (line != "==============================")
            {
                cout << "\n\t====================="
                    << "\n\t=== Linker ERROR: ==="
                    << "\n\t====================="
                    << "\n\t\t"
                    << "ERROR Parsing object file :"
                    << name_of_object_file
                    << "\n\t\tParsing of single section must end with: "
                    << "=============================="
                    << "\n";

                exit(-1);
            }

            /* Remember all of used sections in a vector */
            present_sections.push_back(section_table_entry);
        }

        /**************************/
        /*** Parse Symbol Table ***/ // TODO: move to another function
        /**************************/
        while (std::getline(object_file, line))
        {
            Symbol_Table_Entry* symbol_table_entry = new Symbol_Table_Entry();

            /* Parse it using std::stringstream. It ignores ' ', '\t', '\n' */
            std::stringstream str_stream(line);

            std::string symbol_name; // key in an unordered_map symbol_table

            str_stream >> symbol_name
                       >> symbol_table_entry->value
                       >> symbol_table_entry->in_section
                       >> symbol_table_entry->defined;

            symbol_table_entry->from_file = name_of_object_file;
            insert_to_symbol_table(symbol_name, symbol_table_entry); // Insert
        }

        umap_file_sections.insert({name_of_object_file, present_sections});
        object_file.close();

    }
}


/* ======================================================================== */
/* =============================== ARRANGE ================================ */
/* ======================================================================== */

void
Linker::arrange_sections_with_specified_locations
        (
         map<uint32_t, string>& place_demands,
         vector<string>& names_of_input_object_files
        )
{

    for (const auto& demand : place_demands)
    {
        const uint32_t& demanded_location     = demand.first;
        const string&   demanded_section_name = demand.second;

        check_for_overlap(demanded_location, demanded_section_name);

        location_counter = demanded_location;

        /* Take demanded section from every object file */
        for (const std::string& object_file_name : names_of_input_object_files)
        {
            /* Maybe there is no such section in this object file */
            if ( ! object_file_includes_section(object_file_name, demanded_section_name))
                continue;

            Section_Table_Entry* demanded_section_entry
                                = from_file_get_section(object_file_name,
                                                        demanded_section_name);

            /* Check */
            check_if_it_fits(demanded_section_entry->length, demanded_section_name);

            /* If none of the parts is arranged */
            if (arranged_sections.find(demanded_section_name) == arranged_sections.end())
            {
                Section_Table_Entry* newly_arranged_section = new Section_Table_Entry();

                newly_arranged_section->name        = demanded_section_entry->name;
                newly_arranged_section->location    = location_counter;
                newly_arranged_section->length      = demanded_section_entry->length;
                newly_arranged_section->data        = demanded_section_entry->data;
                newly_arranged_section->relocations = demanded_section_entry->relocations;
                newly_arranged_section->arranged = true;

                arranged_sections.insert( {demanded_section_name, newly_arranged_section} );
            }
            else // Demanded section was already, partly, arranged
            {
                Section_Table_Entry* partly_arranged_section
                                    = arranged_sections[demanded_section_name];

                for (auto& one_pair : symbol_table)
                {
                    Symbol_Table_Entry* curr_st_entry = one_pair.second;

                    if (curr_st_entry->from_file == object_file_name)
                    {
                        curr_st_entry->value += partly_arranged_section->length;
                    }
                }

                /*
                    Here I have to add the current length of arranged data to
                    the offset of every Relocation entry.

                    Let's say that there is some section "wimbledon" in 
                    exactly three different object files.

                    Let's say that we've already grouped sections from the
                    first two object files.

                    Let's say that in first object file, in section "wimbledon"
                    there was data of size 12(decimal) and in second object in
                    section "wimbledon" there was data of size 16(decimal),
                    meaning 16 bytes.

                    That means that, once we've grouped them, now there are
                    a total of 28 bytes in section_entry that is stored in
                    unordered_map "arranged_section" under the key "wimbledon".

                    We want to append the third, and final part, of this
                    section "wimbledon", however imagine that we had this
                    situation in data in this third part(in third object file):

                    0000: 38 f0 00 04   50 12 10 00
                    0008: 00 00 00 00
                          ~~
                          ^
                          |____
                              |
                    From byte 8, there is a symbol_pool value that needs to be
                    embeded using the Relocation table.
                    
                    Offset   type        symbol   addend
                    8        R_GLOB_UND  moon     0


                    If we only append this part, from the third object file, 
                    to the partly_arranged, since there were already 28 bytes,
                    as we've said, then this relocation won't be valid anymore.

                    We will have:

                    XX XX XX XX   XX XX XX XX
                --> XX XX XX XX   XX XX XX XX
                |   XX XX XX XX   XX XX XX XX
                |   XX XX XX XX   38 f0 00 04
                |   50 12 10 00   00 00 00 00
                |                 ~~
                |                 ^
                |                 |
                |                 ------------------------------
                |                                              |
                |   And now our Relocation entry:              |
                |                                              |
                |   Offset   type        symbol   addend       |
                |   8        R_GLOB_UND  moon     0            |
                |                                              |
                |   is NOT right!                              |
                |                                              |
                --------------------------                     |
                                         |                     |
                    It will try to fix this byte, instead of this one.

                    
                    Therefore, to remedy this problem, we have to add the
                    data that was already grouped before we tried to append
                    this current bytes of data(non X's on the drawing).

                    Afterward we'll have the same picture, but our Relocation
                    Entry will look like this:

                    Offset   type        symbol   addend
                    36       R_GLOB_UND  moon     0
                    ^
                    |____________
                                |
                       28 + 8 = 36
                */

                // Do this BEFORE increasing party_arranged->length!!!
                for (auto& relocation_entry : demanded_section_entry->relocations)
                {
                    relocation_entry->offset += partly_arranged_section->length;
                }


                partly_arranged_section->length += demanded_section_entry->length;

                partly_arranged_section->data.insert(partly_arranged_section->data.end(),
                                                     demanded_section_entry->data.begin(),
                                                     demanded_section_entry->data.end());

                /* Don't forget to APPEND(not assign) all the relocations */
                partly_arranged_section->relocations.insert(partly_arranged_section->relocations.end(),
                                                            demanded_section_entry->relocations.begin(),
                                                            demanded_section_entry->relocations.end());
            }

            demanded_section_entry->location = location_counter;
            demanded_section_entry->arranged = true; // TODO: Redundant, but just in case

            
            location_counter += demanded_section_entry->length;

            // So that it prints out the section it overlaps with
            earlier_section_with_specified_location = demanded_section_entry->name;
        }
    }
}


void
Linker::arrange_the_rest_of_the_sections_locations 
        (vector<string>& names_of_input_object_files)
{
    location_counter = 0; // We must begin at 0 as specified in the PDF problem

    for (const std::string& object_file_name : names_of_input_object_files)
    {
        for (Section_Table_Entry*& section_entry : umap_file_sections[object_file_name])
        {
            // if (section_entry->arranged)
            //     continue; // Already arranged

            if (arranged_sections.find(section_entry->name) != arranged_sections.end())
                continue;


            uint32_t end_of_section_data = location_counter + section_entry->length;


            /****************************************************************/
            /*** Try to fit it somewhere, beginning from location_counter ***/
            /****************************************************************/
            std::vector<pair<string, Section_Table_Entry*>> sorted_arranged_sections
                        = get_vector_of_sorted_arranged_sections_by_location_ascending();


            bool found_enough_space = false;

            for (const auto& pair : sorted_arranged_sections)
            {
                const string& name                                     = pair.first;
                const Section_Table_Entry* curr_arranged_section_entry = pair.second;

                /*
                    "end_location_of_curr_sorted_arranged_section_data"

                    Actually the first location AFTER the end of its data.
                    It's uint64_t instead of uint32_t because of the edge case:

                    location = 0xFFFFFFFC;
                    length   = 4;

                    That would mean in memory there is:

                    0xFFFFFFFC: XX // some data
                    0xFFFFFFFD: XX // some data
                    0xFFFFFFFE: XX // some data
                    0xFFFFFFFF: XX // some data

                    which means that:

                        location + length would be 0x100000000

                    That would OVERFLOW for an uint32_t!
                    Therefore, we must use an uint64_t.
                */
                uint64_t end_of_curr_arranged_section_data
                                        = curr_arranged_section_entry->location +
                                          curr_arranged_section_entry->length;

                // '>=' because that address is NOT occupied by curr_arranged_section
                if (location_counter >= end_of_curr_arranged_section_data)
                    continue; // Skip it

                /*
                    If potential start of this section, i.e "location_counter"
                    is within this curr_sorted_arranged_section

                      OR

                    if the end of this section, i.e. "end_of_section_data"
                    is within this curr_sorted_arranged_section

                    
                    then that means it WOULD OVERLAP if we were to place it
                    here and therefore we are going to "skip" this one by
                    setting our "location_counter" to the
                    end_of_curr_arranged_section_data and we're going to try
                    again with the next sorted_arranged_section.
                */
                if (
                       (
                        location_counter >= curr_arranged_section_entry->location
                         &&
                        location_counter  < end_of_curr_arranged_section_data
                       )
                           || 
                       (
                        end_of_section_data >= curr_arranged_section_entry->location
                         &&
                        end_of_section_data < end_of_curr_arranged_section_data
                       )
                   )
                {
                    /* This is the first location AFTER the end of the arranged section data*/
                    location_counter = end_of_curr_arranged_section_data;
                }
                else // It DOESN'T overlap, everything is fine!
                {
                    /*
                        Here, we're SURE it DOES fit in memory, because we'll
                        enter this "else" only if this section can fit BEFORE
                        some already sorted_arranged_section.

                        Therefore, we don't have to check:
                        check_if_it_fits();
                    */
                    found_enough_space = true;
                    break;
                }
            }

            if ( ! found_enough_space)
            {

                pair<string, Section_Table_Entry*> last_pair
                                            = sorted_arranged_sections.back();

                const string&              last_arranged_section_name  = last_pair.first;
                const Section_Table_Entry* last_arranged_section_entry = last_pair.second;

                /* It's uint64_t for the same reason as above */
                uint64_t end_of_last_arranged_section_data
                                    = last_arranged_section_entry->location +
                                      last_arranged_section_entry->length;


                location_counter = end_of_last_arranged_section_data;

                check_if_it_fits(section_entry->length, section_entry->name);
            }
            else // TODO: This is redundant
                check_if_it_fits(section_entry->length, section_entry->name);

            
            /*
               At this point, this is ALWAYS going to be a non-arranged section
               because if it were already arranged - we wouldn't be here.
            */
            Section_Table_Entry* newly_arranged_section = new Section_Table_Entry();

            newly_arranged_section->name        = section_entry->name;
            newly_arranged_section->location    = location_counter;
            newly_arranged_section->length      = section_entry->length;
            newly_arranged_section->data        = section_entry->data;
            newly_arranged_section->relocations = section_entry->relocations;
            newly_arranged_section->arranged    = true; // TODO: Here, not down?

            arranged_sections.insert( {section_entry->name, newly_arranged_section} );

            // TODO: Careful
            section_entry->location = location_counter;
            location_counter += section_entry->length;




            /* Process this section "section_entry" for all the files */
            for (const std::string& other_object_file_name : names_of_input_object_files)
            {
                if (other_object_file_name == object_file_name)
                    continue; // because we've already processed it in this object_file

                std::vector<Section_Table_Entry*> vec_sections_in_other_object_file
                                = umap_file_sections[other_object_file_name];

                for (int i = 0; i < vec_sections_in_other_object_file.size(); i++)
                {
                    if (
                        vec_sections_in_other_object_file[i]->name
                         ==
                        section_entry->name
                       )
                    {
                        Section_Table_Entry* other_section_entry
                                    = vec_sections_in_other_object_file[i];



                        /* Party arranged section */
                        Section_Table_Entry* partly_arranged_section
                            = arranged_sections[section_entry->name];

                    
                        for (auto& one_pair : symbol_table)
                        {
                            Symbol_Table_Entry* curr_st_entry = one_pair.second;

                            if (curr_st_entry->from_file == other_object_file_name)
                            {
                                curr_st_entry->value += partly_arranged_section->length;
                            }
                        }

                        /* Check the long explanation above (with drawings) */
                        // Do this BEFORE increasing party_arranged->length!!!
                        for (auto& relocation_entry : other_section_entry->relocations)
                        {
                            relocation_entry->offset += partly_arranged_section->length;
                        }

                        partly_arranged_section->length += other_section_entry->length;

                        partly_arranged_section->data.insert(partly_arranged_section->data.end(),
                                                             other_section_entry->data.begin(),
                                                             other_section_entry->data.end());

                        /* Move location_counter by the additional data size */
                        location_counter += other_section_entry->length;

                        /* Don't forget to APPEND(not assign) all the relocations */
                        partly_arranged_section->relocations.insert(partly_arranged_section->relocations.end(),
                                                                    other_section_entry->relocations.begin(),
                                                                    other_section_entry->relocations.end());
                    }
                }
            }

            /* Afterwards, we're completely done with this section! */
            section_entry->arranged = true;
        }
    }
}


void
Linker::arrange_locations_of_sections(map<uint32_t, string>& place_demands,
                                      vector<string>& names_of_input_object_files)
{
    arrange_sections_with_specified_locations (place_demands, names_of_input_object_files);
    arrange_the_rest_of_the_sections_locations(names_of_input_object_files);
}




/* ========================================================================= */
/* =============================   RESOLVE   =============================== */
/* ========================================================================= */

void Linker::resolve_final_values_of_symbols_in_symbol_table()
{
    /* There must NOT be any UND symbols */
    scan_for_UND_symbols();

    for (auto& name_and_entry : symbol_table)
    {
        const string&        name          = name_and_entry.first;
        Symbol_Table_Entry*&  symbol_entry = name_and_entry.second;


        // VUCE: This probably doesn't work!
        // Section_Table_Entry* section_entry = from_file_get_arranged_section(symbol_entry->from_file,
        //                                                            symbol_entry->in_section);

        Section_Table_Entry* section_entry = arranged_sections[symbol_entry->in_section];
        

        /* Final value */
        symbol_entry->value += section_entry->location;
    }
}



void Linker::resolve_relocation_entries()
{
    for (auto& name_and_entry : arranged_sections)
    {
        const string&         name          = name_and_entry.first;
        Section_Table_Entry*& section_entry = name_and_entry.second;

        for (Relocation_Table_Entry*& relocation_entry : section_entry->relocations)
        {
            if (relocation_entry->type == R_GLOB_UND) // R_GLOB_UND == 0
            {
                // final_value = absolute_value
                uint32_t final_value = symbol_table[relocation_entry->symbol]->value;

                /* In Section at Location FIX 4 Bytes */
                // 4B = 32bits --> size of standard_or_symbol literal
                for (int i = 0; i < 4; i++)
                {
                    uint8_t byte = (final_value >> (i * 8)) & 0xFF;

                    section_entry->data[relocation_entry->offset + i] = byte;
                }
            }
            else // relocation_entry->type == R_LOC   // R_LOC == 1
            {
                Section_Table_Entry* relative_section
                                = arranged_sections[relocation_entry->symbol];

                // final_value = location + addend
                uint32_t final_value = relative_section->location + relocation_entry->addend;

                /* In Section at Location FIX 4 Bytes */
                // 4B = 32bits --> size of standard_or_symbol literal
                for (int i = 0; i < 4; i++)
                {
                    uint8_t byte = (final_value >> (i * 8)) & 0xFF;

                    section_entry->data[relocation_entry->offset + i] = byte;
                }
            }
        }
    }
}


/* ========================================================================= */
/* =============================  DUMP HEX   =============================== */
/* ========================================================================= */

void Linker::create_hex_file(string output_hex_file_name)
{
    const uint8_t MAX_BYTES_ON_LINE = 8; // 8 Bytes in one "line"

    map<uint32_t, vector<uint8_t>> map_atAddress_vecBytes;
    for (auto& name_and_entry : arranged_sections)
    {
        const string&          name          = name_and_entry.first;
        Section_Table_Entry*&  section_entry = name_and_entry.second;

        map_atAddress_vecBytes[section_entry->location] = section_entry->data;
    }

    location_counter = 0; // Reset location_counter

    /* Open file for writing */
    ofstream output_hex_file(output_hex_file_name);

    uint8_t bytes_on_line = 0;
    for (auto& address_and_vec : map_atAddress_vecBytes)
    {
        const uint32_t&   curr_start_address = address_and_vec.first;
        vector<uint8_t>&  vec_bytes          = address_and_vec.second; // data

        /* Print Starting Address of the data */
        if (location_counter != curr_start_address || curr_start_address == 0)
        {
            if (location_counter > 0)
                output_hex_file << "\n";

            location_counter = curr_start_address;
            bytes_on_line = 0;

            
            output_hex_file << std::setfill('0')
                            << std::setw(8)
                            << std::hex
                            << location_counter
                            << ": ";
        }

        /* Print the rest */
        for (uint8_t& byte : vec_bytes)
        {
            if (bytes_on_line == MAX_BYTES_ON_LINE)
            {
                bytes_on_line = 0; // Reset

                output_hex_file << "\n";
                output_hex_file << std::setfill('0')
                                << std::setw(8)
                                << std::hex
                                << location_counter
                                << ": ";
            }

            output_hex_file << std::setfill('0')
                            << std::setw(2)
                            << std::hex
                            << static_cast<int>(byte);

            location_counter++;
            bytes_on_line++;

            if (bytes_on_line < MAX_BYTES_ON_LINE)
                output_hex_file << " ";
        }
    }

    output_hex_file.close();
}
