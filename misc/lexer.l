%{
    #include "parser.hpp"
    #include <string>

    using namespace std;

    int lexerror (string msg);
    int yyerror(const char*);

    int line_number = 0;

%}

%option noyywrap

%option outfile="misc/lexer.cpp" header-file="misc/lexer.hpp"


/* Helper Regular Expressions */
BLANK            [ \t]
COMMENT          "#".*
HEX              0[Xx][0-9A-Fa-f]+
DECIMAL          [0-9]+
LABEL            [a-zA-Z0-9_]+:
IDENTIFICATOR    [A-Za-z_][A-Za-z0-9_]*

/* Rules */
%%

{COMMENT}                   { /* DO NOTHING */  }
{BLANK}                     { }

","                         { return COMMA;     }
"$"                         { return DOLLAR;    }
"["                         { return LBRACKET;  }
"]"                         { return RBRACKET;  }
"+"                         { return PLUS;      }
"\""                        { return QUOTE;     }
\n                          { line_number++; return EOL;       }

"halt"                      { return HALT;    }
"int"                       { return INT;     }
"iret"                      { return IRET;    }
"call"                      { return CALL;    }
"ret"                       { return RET;     }
"jmp"                       { return JMP;     }
"beq"                       { return BEQ;     }
"bne"                       { return BNE;     }
"bgt"                       { return BGT;     }
"push"                      { return PUSH;    }
"pop"                       { return POP;     }
"xchg"                      { return XCHG;    }
"add"                       { return ADD;     }
"sub"                       { return SUB;     }
"mul"                       { return MUL;     }
"div"                       { return DIV;     }
"not"                       { return NOT;     }
"and"                       { return AND;     }
"or"                        { return OR;      }
"xor"                       { return XOR;     }
"shl"                       { return SHL;     }
"shr"                       { return SHR;     }
"ld"                        { return LD;      }
"st"                        { return ST;      }
"csrrd"                     { return CSRRD;   }
"csrwr"                     { return CSRWR;   }

".word"                     { return WORD;    }
".skip"                     { return SKIP;    }
".global"                   { return GLOBAL;  }
".extern"                   { return EXTERN;  }
".section"                  { return SECTION; }
".end"                      { return END; yy_accept; } // yy_accept - Clear buf

"."{IDENTIFICATOR}          { lexerror(yytext); }

"%status"                   { yylval.num = 0; return CSR; }
"%handler"                  { yylval.num = 1; return CSR; }
"%cause"                    { yylval.num = 2; return CSR; }

"%r0"                       { yylval.num = 0;  return GPR; }
"%r1"                       { yylval.num = 1;  return GPR; }
"%r2"                       { yylval.num = 2;  return GPR; }
"%r3"                       { yylval.num = 3;  return GPR; }
"%r4"                       { yylval.num = 4;  return GPR; }
"%r5"                       { yylval.num = 5;  return GPR; }
"%r6"                       { yylval.num = 6;  return GPR; }
"%r7"                       { yylval.num = 7;  return GPR; }
"%r8"                       { yylval.num = 8;  return GPR; }
"%r9"                       { yylval.num = 9;  return GPR; }
"%r10"                      { yylval.num = 10; return GPR; }
"%r11"                      { yylval.num = 11; return GPR; }
"%r12"                      { yylval.num = 12; return GPR; }
"%r13"                      { yylval.num = 13; return GPR; }

"%sp"                       { yylval.num = 14; return GPR; }
"%pc"                       { yylval.num = 15; return GPR; }

{DECIMAL}                   { yylval.num = atoi(yytext); return NUMBER; }
{HEX}                       {
                              // It's base 16, because we are handling
                              // Hexadecimal numbers.
                              //
                              //           strtol(string,  end, base);
                              yylval.num = strtol(yytext, NULL, 16);

                              return NUMBER;
                            }
{LABEL}                     {
                              // "some_label:" will become "some_label\0"

                              // Instead of ':', place '\0' character
                              yytext[strlen(yytext) - 1] = '\0';

                              yylval.str = yytext;
                              return LABEL;
                            }
{IDENTIFICATOR}             { yylval.str = yytext; return STRING; }
.                           { lexerror(yytext);                   }

%%

// User code

/*
    Either:
        1. set: %option noyywrap 
            or
        2. make sure yywrap() return 1.
*/
// int yywrap() { return 0; }

int lexerror (string str)
{
    printf("No such directive: %s", str);
    yyerror(str.c_str());
    exit(1);
}

int yyerror(const char* msg)
{
    fprintf(stderr, "lllexer error at line: %d\n", line_number);
    return 0;
}
