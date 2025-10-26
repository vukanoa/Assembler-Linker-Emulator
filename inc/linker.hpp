#include <vector>
#include <string>
#include <unordered_map>
#include <map>
#include <cstdint>

using namespace std;


class Relocation_Table_Entry {
public:
    uint16_t offset;
    uint8_t  type;    // R_GLOB_UND = 0       |         R_LOC = 1
    string   symbol;
    int      addend;
};


class Section_Table_Entry {
public:
    string   name;
    uint32_t length;

    uint32_t location;  // New
    bool     arranged;  // New

    vector<uint8_t> data;

    vector<Relocation_Table_Entry*> relocations;
};


class Symbol_Table_Entry {
public:
    uint32_t value;
    string   in_section;
    bool     defined;
    string   from_file;  // New
};

class Linker {
public:
    static Linker& getInstance() // Signleton Design-Pattern
    {
        static Linker instance;
        return instance;
    }

private:
    Linker() {}; // Private Constructor

    uint64_t location_counter = 0x0000000000000000; // Initially 0x00000000!

    string earlier_section_with_specified_location = "";

    bool option_hex_ON = false;
    bool option_out_ON = false;

    unordered_map<string, vector<Section_Table_Entry*>> umap_file_sections;
    unordered_map<string, Symbol_Table_Entry*>          symbol_table;
    unordered_map<string, Section_Table_Entry*>         arranged_sections;

public:
    ~Linker();
    Linker(Linker const &) = delete;          // Don't implement
    void operator=(Linker const &) = delete;  // Don't implement

    /* Constants */
    const uint32_t LAST_ADDRESS = 0xFFFFFFFF;

    const uint8_t R_GLOB_UND = 0;
    const uint8_t R_LOC      = 1;




    /* Read Helpers */
    void check_presence_of_mandatory_options();
    void set_hex_option_ON();
    void set_out_option_ON();

    /* Helpers */
    bool exists_in_symbol_table (std::string& name);
    void insert_to_symbol_table (std::string& name, Symbol_Table_Entry* symbol_table_entry);
    
    vector<pair<string, Section_Table_Entry*>>
    get_vector_of_sorted_arranged_sections_by_location_ascending ();

    /* Scanners & Checks */
    void scan_for_UND_symbols ();
    void check_for_overlap (const uint32_t& demanded_location, const string& section_name);
    void check_if_it_fits  (const uint32_t& section_length   , const string& section_name);

    /* Parsers and formatters */
    std::vector<uint8_t> parse_bytes (const std::string& line);
    std::string          format_byte (uint8_t byte);


    /* Printers */
    void print_data                  (Section_Table_Entry* section_entry);
    void print_relocations           (Section_Table_Entry* section_entry);
    void print_section_entry         (Section_Table_Entry* section_entry);
    void print_all_sections          ();
    void print_all_arranged_sections ();
    void print_symbol_table          ();




    /* About Section */
    bool                 object_file_includes_section
                         (string object_file_name, string section_name);

    Section_Table_Entry* from_file_get_section
                         (string object_file_name, string section_name);





    /*  Fill   */
    void fill_structures_from_object_files (vector<string> names_of_input_object_files);


    /* Arrange */
    void arrange_locations_of_sections
    (map<uint32_t, string>& place_demands, vector<string>& names_of_input_object_files);

    void arrange_sections_with_specified_locations
    (map<uint32_t, string>& place_demands, vector<string>& names_of_input_object_files);

    void arrange_the_rest_of_the_sections_locations
    (vector<string>& names_of_input_object_files);


    /* Resolve */
    void resolve_final_values_of_symbols_in_symbol_table();
    void resolve_relocation_entries ();


    /* Dump Hex */
    void create_hex_file (string output_hex_file_name);
};
