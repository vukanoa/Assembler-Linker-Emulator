%{

#include <iostream>
#include <vector>
#include <string>
#include "../inc/assembler.hpp"

using namespace std;

int yylex(void);
void yyerror(const char*);

Operand operand;
std::vector<std::string> vec_symbols;

%}

%output   "misc/parser.cpp"
%defines  "misc/parser.hpp"


%union {
    int num;
    char* str;
}

%token COMMA
%token DOLLAR
%token LBRACKET
%token RBRACKET
%token PLUS
%token QUOTE
%token EOL

%token HALT
%token INT
%token IRET
%token CALL
%token RET
%token JMP
%token BEQ
%token BNE
%token BGT
%token PUSH
%token POP
%token XCHG
%token ADD
%token SUB
%token MUL
%token DIV
%token NOT
%token AND
%token OR
%token XOR
%token SHL
%token SHR
%token LD
%token ST
%token CSRRD
%token CSRWR

%token WORD
%token SKIP
%token GLOBAL
%token EXTERN
%token SECTION
%token END

%token<num> CSR
%token<num> GPR

%token<num> NUMBER
%token<str> LABEL
%token<str> STRING


%%

input
    : input line
    | line
    ;

line
    : instruction EOL
    { /* Nothing */ }
    | directive EOL
    { /* Nothing */ }
    | LABEL EOL
    { Assembler::getInstance().label($1); }
    | LABEL instruction EOL
    { Assembler::getInstance().label($1); }
    | LABEL directive EOL
    { Assembler::getInstance().label($1); }
    | EOL
    { /* Nothing */ }
    ;

instruction
    : HALT
    { Assembler::getInstance().instr_halt(); }
    | INT
    { Assembler::getInstance().instr_int(); }
    | IRET
    { Assembler::getInstance().instr_iret(); }
    | CALL operand_jmp
    { Assembler::getInstance().instr_call(operand); }
    | RET
    { Assembler::getInstance().instr_ret(); }
    | JMP operand_jmp
    { Assembler::getInstance().instr_jmp(operand); }
    | BEQ GPR COMMA GPR COMMA operand_jmp
    { Assembler::getInstance().instr_beq($2, $4, operand); }
    | BNE GPR COMMA GPR COMMA operand_jmp
    { Assembler::getInstance().instr_bne($2, $4, operand); }
    | BGT GPR COMMA GPR COMMA operand_jmp
    { Assembler::getInstance().instr_bgt($2, $4, operand); }
    | PUSH GPR
    { Assembler::getInstance().instr_push($2); }
    | POP GPR
    { Assembler::getInstance().instr_pop($2); }
    | XCHG GPR COMMA GPR
    { Assembler::getInstance().instr_xchg($2, $4); }
    | ADD GPR COMMA GPR
    { Assembler::getInstance().instr_add($2, $4); }
    | SUB GPR COMMA GPR
    { Assembler::getInstance().instr_sub($2, $4); }
    | MUL GPR COMMA GPR
    { Assembler::getInstance().instr_mul($2, $4); }
    | DIV GPR COMMA GPR
    { Assembler::getInstance().instr_div($2, $4); }
    | NOT GPR
    { Assembler::getInstance().instr_not($2); }
    | AND GPR COMMA GPR
    { Assembler::getInstance().instr_and($2, $4); }
    | OR GPR COMMA GPR
    { Assembler::getInstance().instr_or($2, $4); }
    | XOR GPR COMMA GPR
    { Assembler::getInstance().instr_xor($2, $4); }
    | SHL GPR COMMA GPR
    { Assembler::getInstance().instr_shl($2, $4); }
    | SHR GPR COMMA GPR
    { Assembler::getInstance().instr_shr($2, $4); }
    | LD operand_data COMMA GPR
    { Assembler::getInstance().instr_ld(operand, $4); }
    | ST GPR COMMA operand_data
    { Assembler::getInstance().instr_st($2, operand); }
    | CSRRD CSR COMMA GPR
    { Assembler::getInstance().instr_csrrd($4, $2); }
    | CSRWR GPR COMMA CSR
    { Assembler::getInstance().instr_csrwr($2, $4); }
    ;

directive
    : GLOBAL list_symbols
    { Assembler::getInstance().directive_global(vec_symbols); vec_symbols.clear(); }
    | EXTERN list_symbols
    { Assembler::getInstance().directive_extern(vec_symbols); vec_symbols.clear(); }
    | SECTION STRING
    { Assembler::getInstance().directive_section($2); }
    | WORD list_symbol_or_literal
    { /* Nothing */ }
    | SKIP NUMBER
    { Assembler::getInstance().directive_skip($2); }
    | END
    { Assembler::getInstance().directive_end(); }
    ;

list_symbols
    : STRING
    { vec_symbols.push_back($1); }
    | list_symbols COMMA STRING
    { vec_symbols.push_back($3); }
    ;

list_symbol_or_literal
    : STRING
    { Assembler::getInstance().directive_word($1); }
    | NUMBER
    { Assembler::getInstance().directive_word_lit($1); }
    | list_symbol_or_literal COMMA STRING
    { Assembler::getInstance().directive_word($3); }
    | list_symbol_or_literal COMMA NUMBER
    { Assembler::getInstance().directive_word_lit($3); }
    ;

operand_data
    : DOLLAR NUMBER
    { operand.addr_mode = LIT; operand.literal = $2; }
    | DOLLAR STRING
    { operand.addr_mode = SYM; operand.symbol = $2; }
    | NUMBER
    { operand.addr_mode = MEM_LIT; operand.literal = $1; }
    | STRING
    { operand.addr_mode = MEM_SYM; operand.symbol = $1; }
    | GPR
    { operand.addr_mode = REG; operand.reg = $1; }
    | LBRACKET GPR RBRACKET
    { operand.addr_mode = MEM_REG; operand.reg = $2;  }
    | LBRACKET GPR PLUS NUMBER RBRACKET
    { operand.addr_mode = MEM_REG_PLUS_LIT; operand.reg = $2; operand.literal = $4; }
    | LBRACKET GPR PLUS STRING RBRACKET
    { operand.addr_mode = MEM_REG_PLUS_SYM; operand.reg = $2; operand.symbol = $4; }
    ;

operand_jmp
    : NUMBER
    { operand.addr_mode = MEM_LIT; operand.literal = $1; }
    | STRING
    { operand.addr_mode = MEM_SYM; operand.symbol = $1; }
    ;

%%
