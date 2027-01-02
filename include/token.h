
#pragma once

#ifdef IN
#undef IN
#endif

#ifdef TRUE
#undef TRUE
#endif

#ifdef FALSE
#undef FALSE
#endif

#ifdef THIS
#undef THIS
#endif

#include <string>

enum ChainTokenType {
    // Keywords
    APP, WINDOW, FUNC, EXPOSE, CONNECT, PACKAGE, SH, FOR, IN_CL, SET,
    WHILE, IF, ELIF, ELSE, IMPORT, RETURN, TRY, CATCH, MATCH,
    TRUE_CL, FALSE_CL, CLEAR, CLS, AND, OR, BREAK, CONTINUE,

    CLASS, INIT, NEW, THIS_CL, EXTERN,

    // Bitwise operators
    BIT_AND, BIT_OR, XOR, LSHIFT, RSHIFT,

    // Compound assignments
    PLUS_PLUS,
    PLUS_EQ, MINUS_EQ, STAR_EQ, SLASH_EQ, MOD_EQ,

    // Structural
    INDENT, DEDENT, NEWLINE, EOF_TOKEN, COMMA, COLON, HASH, SEMICOLON,

    // Literals & identifiers
    IDENTIFIER, STRING, CHAR_TOKEN, TOKEN_NUM, TOKEN_FLOAT,

    // Symbols
    LBRACE, RBRACE, LPAREN, RPAREN, LBRACKET, RBRACKET,
    ARROW, DOT, PLUS, MINUS, STAR, SLASH, MOD, FAT_ARROW,

    // Comparison & assignment
    BANG, BANG_EQ,
    ASSIGN,
    LT, GT, EQ_EQ,
    LE, GE
};

struct Token {
    ChainTokenType type;
    std::string value;
    int line;
    int column;
};
