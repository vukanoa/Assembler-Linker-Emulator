#include <stdio.h>
#include "../misc/parser.hpp"
#include "../misc/lexer.hpp"
#include "../inc/assembler.hpp"

#define DEFAULT "default.o"
#define FAILURE -1
#define SUCCESS 0

int main(int argc, char* argv[])
{
    if (argc < 2)
    {
        printf("\n\tAssembler ERROR: Please, provide arguments. Correct formats are:\n");
        printf("\n\t\t1. ./assembler <input.s>");
        printf("\n\t\t\tor");
        printf("\n\t\t2. ./assembler -o <output.o> <input.s>");

        printf("\n\n");

        return EXIT_FAILURE;
    }

    // Assembling the input file which is specified as the LAST argument
    freopen(argv[argc-1], "r", stdin); // Open the input file for "reading"

    const char* output = DEFAULT;

    for (int i = 1; i < argc-1; i++)
    {
        // Once some argument is exactly "-o", the next one is the name of the
        // correct output.

        // It may be that "-o" is not immediately the 2nd arg, that's why we
        // are iterating instead of checking the 2nd one right away.

        // However, the very last argument, meaning argc_th one MUST BE the
        // one input and only input file.
        if (strcmp(argv[i], "-o") == 0)
            output = argv[++i];
    }

    Assembler::getInstance().new_object_file_name(output);

    Assembler::getInstance().output_object_file = std::ofstream(output); // Open for writing




/* --printing-- */
// std::cout << "\n\t--------------------- STARTED PARSING ---------\n\n";
    if (yyparse())
    {
        return EXIT_FAILURE;
    }

/* --printing-- */
// std::cout << "\n\t--------------------- FINISHED PARSING ---------\n\n";

    fclose(stdin);
    freopen(argv[argc-1], "r", stdin);                   // Close input  file
    Assembler::getInstance().output_object_file.close(); // Close output file

/* --printing-- */
// printf("\n\n\tAssembler: Input file \"%s\" has been SUCCESSFULLY assembled!\n\n", argv[argc-1]);

    return EXIT_SUCCESS;
}
