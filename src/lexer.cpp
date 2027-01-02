#include "lexer.h"
#include "types.h"
#include <cctype>
#include <stdexcept>
#include <unordered_map>

static const std::unordered_map<std::string, ChainTokenType> keywords = {
    {"app", ChainTokenType::APP},            {"for", ChainTokenType::FOR},            {"while", ChainTokenType::WHILE},
    {"if", ChainTokenType::IF},              {"elif", ChainTokenType::ELIF},          {"else", ChainTokenType::ELSE},
    {"window", ChainTokenType::WINDOW},      {"func", ChainTokenType::FUNC},          {"return", ChainTokenType::RETURN},  
    {"expose", ChainTokenType::EXPOSE},      {"connect", ChainTokenType::CONNECT},    {"import", ChainTokenType::IMPORT}, 
   
    {"try", ChainTokenType::TRY}, {"catch", ChainTokenType::CATCH}, {"extern", ChainTokenType::EXTERN},
    {"class", ChainTokenType::CLASS}, {"init", ChainTokenType::INIT}, {"new", ChainTokenType::NEW}, {"this", ChainTokenType::THIS_CL}, 

    {"package", ChainTokenType::PACKAGE},    {"sh", ChainTokenType::SH},
    {"in", ChainTokenType::IN_CL},              {"set", ChainTokenType::SET},
    {"break", ChainTokenType::BREAK},			{"continue", ChainTokenType::CONTINUE}, 
    {"and", ChainTokenType::AND}, 			{"or", ChainTokenType::OR}, 
    {"true", ChainTokenType::TRUE_CL},          {"false", ChainTokenType::FALSE_CL}, 
    {"clear", ChainTokenType::CLEAR},        {"cls", ChainTokenType::CLS},
    {"match", ChainTokenType::MATCH} 
};

Lexer::Lexer(const std::string& source) : src(source), pos(0), line(1), column(1) {
    indentStack.push_back(0);
}

char Lexer::peek() const {
    if (pos >= src.size()) return '\0';
    return src[pos];
}

char Lexer::advance() {
    char c = peek();
    pos++; column++;
    return c;
}

bool Lexer::match(char expected) {
    if (peek() != expected) return false;
    advance();
    return true;
}

Token Lexer::makeToken(ChainTokenType type, const std::string& value) {
    return Token{type, value, line, column};
}

void Lexer::skipWhitespace() {
    while (peek() == ' ' || peek() == '\t' || peek() == '\r') {
        advance();
    }
}

Token Lexer::identifier() {
    int startCol = column;
    std::string value;
    while (std::isalnum(peek()) || peek() == '_') value += advance();
    auto it = keywords.find(value);
    if (it != keywords.end()) return Token{it->second, value, line, startCol};
    return Token{ChainTokenType::IDENTIFIER, value, line, startCol};
}

Token Lexer::stringLiteral() {
    int startCol = column;
    std::string value;
    advance(); 
    
    while (peek() != '"' && peek() != '\0') {
        if (peek() == '\n') {
            value += advance();
            line++;      
            column = 1;  
            continue;
        }
        
        if (peek() == '\\') {
            advance(); 
            if (peek() == '\0') throw ChainError(line, column, "Unterminated string");
            
            char escaped = advance();
            if (escaped == 'n') value += '\n';
            else if (escaped == 't') value += '\t';
            else if (escaped == '"') value += '"';
            else if (escaped == '\\') value += '\\';
            else value += escaped;
        } else {
            value += advance();
        }
    }
    
    if (!match('"')) throw ChainError(line, column, "Unterminated string");
    return Token{ChainTokenType::STRING, value, line, startCol};
}

void Lexer::handleIndentation(std::vector<Token>& tokens) {
    int count = 0;
    while (peek() == ' ') { advance(); count++; }
    if (peek() == '\n' || peek() == '\0') return;
    int currentIndent = indentStack.back();
    if (count > currentIndent) {
        indentStack.push_back(count);
        tokens.push_back(makeToken(ChainTokenType::INDENT));
    } else {
        while (count < currentIndent) {
            indentStack.pop_back();
            currentIndent = indentStack.back();
            tokens.push_back(makeToken(ChainTokenType::DEDENT));
        }
        if (count != currentIndent) throw std::runtime_error("Invalid indentation");
    }
}

void Lexer::skipComment() {
    while (peek() != '\n' && peek() != '\0') advance();
}

Token Lexer::number() {
    int startCol = column;
    std::string value;
    bool isFloat = false;
    while (std::isdigit(peek())) value += advance();
    if (peek() == '.') {
        isFloat = true; value += advance();
        while (std::isdigit(peek())) value += advance();
    }
    return Token{isFloat ? ChainTokenType::TOKEN_FLOAT : ChainTokenType::TOKEN_NUM, value, line, startCol}; 
}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> tokens;
    while (pos < src.size()) {
        char c = peek();

        if (c == '#') { 
            if (src.substr(pos, 8) == "#include" || src.substr(pos, 7) == "#define") {
                int startCol = column;
                std::string val;
                while(peek() != '\n' && peek() != '\0') val += advance();
                tokens.push_back(Token{ChainTokenType::IDENTIFIER, val, line, startCol});
                continue;
            }
            skipComment(); 
            continue; 
        }
        
        if (c == '\n') { advance(); tokens.push_back(makeToken(ChainTokenType::NEWLINE)); line++; column = 1; handleIndentation(tokens); continue; }
        if (c == ' ' || c == '\t') { skipWhitespace(); continue; }
        if (std::isalpha(c) || c == '_') { 
            Token idToken = identifier();
            tokens.push_back(idToken); 

            if (idToken.type == ChainTokenType::EXTERN) {
                skipWhitespace();
                if (peek() == '"') {
                    tokens.push_back(stringLiteral()); 
    
                    auto skipSpaceAndNewlines = [&]() {
                        while (peek() == ' ' || peek() == '\t' || peek() == '\n' || peek() == '\r') {
                            if (peek() == '\n') { line++; column = 1; }
                            advance();
                        }
                    };

                    skipSpaceAndNewlines();
 
                    if (peek() == '"') {
                        tokens.push_back(stringLiteral());
                        skipSpaceAndNewlines();
                    }

                    if (peek() == '{') {
                        advance(); 
                        tokens.push_back(makeToken(ChainTokenType::LBRACE, "{"));
                        
                        std::string rawCode = "";
                        int braceCount = 1;
                        bool inString = false;
                        bool inChar = false;
                        bool inLineComment = false;
                        bool inBlockComment = false;
                        
                        while (braceCount > 0 && pos < src.size()) {
                            char c = peek();
                            char nextC = (pos + 1 < src.size()) ? src[pos + 1] : '\0';

                            if (c == '\n') {
                                line++; column = 1;
                                inLineComment = false; 
                            }
                            if (!inString && !inChar && !inBlockComment && c == '/' && nextC == '/') {
                                inLineComment = true;
                            }
                            if (!inString && !inChar && !inLineComment && c == '/' && nextC == '*') {
                                inBlockComment = true;
                            }
                            if (inBlockComment && c == '*' && nextC == '/') {
                                rawCode += advance(); 
                                rawCode += advance(); 
                                inBlockComment = false;
                                continue;
                            }

                            if (!inLineComment && !inBlockComment) {
                                if (c == '"' && !inChar) {
                                    if (rawCode.empty() || rawCode.back() != '\\') {
                                        inString = !inString;
                                    }
                                }
                                else if (c == '\'' && !inString) {
                                    if (rawCode.empty() || rawCode.back() != '\\') {
                                        inChar = !inChar;
                                    }
                                }
                            }

                            if (!inString && !inChar && !inLineComment && !inBlockComment) {
                                if (c == '{') braceCount++;
                                else if (c == '}') {
                                    braceCount--;
                                    if (braceCount == 0) break; 
                                }
                            }
                            
                            rawCode += advance();
                        }
                        
                        tokens.push_back(makeToken(ChainTokenType::STRING, rawCode));
                        
                        if (peek() == '}') {
                            advance(); 
                            tokens.push_back(makeToken(ChainTokenType::RBRACE, "}"));
                        }
                    }
                }
            }
            continue; 
        }
        if (std::isdigit(c)) { tokens.push_back(number()); continue; }
        if (c == '"') { tokens.push_back(stringLiteral()); continue; }
        if (c == '\'') { /* Existing single-quote char logic... */ }

        if (c == ';') { advance(); tokens.push_back(makeToken(ChainTokenType::SEMICOLON, ";")); continue; }
        if (c == '%') { 
            advance(); 
            if (match('=')) tokens.push_back(makeToken(ChainTokenType::MOD_EQ, "%="));
            else tokens.push_back(makeToken(ChainTokenType::MOD, "%")); 
            continue; 
        }
        if (c == '~') { advance(); tokens.push_back(makeToken(ChainTokenType::IDENTIFIER, "~")); continue; }
        if (c == '?') { advance(); tokens.push_back(makeToken(ChainTokenType::IDENTIFIER, "?")); continue; }
        if (c == '\\') { advance(); tokens.push_back(makeToken(ChainTokenType::IDENTIFIER, "\\")); continue; }
        if (c == '$') { advance(); tokens.push_back(makeToken(ChainTokenType::IDENTIFIER, "$")); continue; }
        
        if (c == '!') {
            advance();
            if (match('=')) tokens.push_back(makeToken(ChainTokenType::BANG_EQ, "!="));
            else tokens.push_back(makeToken(ChainTokenType::BANG, "!"));
            continue;
        }
        
        if (c == '(') { advance(); tokens.push_back(makeToken(ChainTokenType::LPAREN, "(")); continue; }
        if (c == ')') { advance(); tokens.push_back(makeToken(ChainTokenType::RPAREN, ")")); continue; }
        if (c == '[') { advance(); tokens.push_back(makeToken(ChainTokenType::LBRACKET, "[")); continue; }
        if (c == ']') { advance(); tokens.push_back(makeToken(ChainTokenType::RBRACKET, "]")); continue; }
        if (c == '{') { advance(); tokens.push_back(makeToken(ChainTokenType::LBRACE, "{")); continue; }
        if (c == '}') { advance(); tokens.push_back(makeToken(ChainTokenType::RBRACE, "}")); continue; }
        if (c == '.') { advance(); tokens.push_back(makeToken(ChainTokenType::DOT, ".")); continue; }
        if (c == ',') { advance(); tokens.push_back(makeToken(ChainTokenType::COMMA, ",")); continue; }
        if (c == ':') { advance(); tokens.push_back(makeToken(ChainTokenType::COLON, ":")); continue; }

        if (c == '*') { advance(); tokens.push_back(makeToken(ChainTokenType::STAR, "*")); continue; }
        if (c == '/') { advance(); tokens.push_back(makeToken(ChainTokenType::SLASH, "/")); continue; }
        
        if (c == '&') { advance(); tokens.push_back(makeToken(ChainTokenType::BIT_AND, "&")); continue; }
        if (c == '|') { advance(); tokens.push_back(makeToken(ChainTokenType::BIT_OR, "|")); continue; }
        if (c == '^') { advance(); tokens.push_back(makeToken(ChainTokenType::XOR, "^")); continue; }
        
        if (c == '<') {
            advance();
            if (match('<')) tokens.push_back(makeToken(ChainTokenType::LSHIFT, "<<"));
            else if (match('=')) tokens.push_back(makeToken(ChainTokenType::LT, "<=")); //  i'm forgot about this :") 
            else tokens.push_back(makeToken(ChainTokenType::LT, "<"));
            continue;
        }
        
        if (c == '>') {
            advance();
            if (match('>')) tokens.push_back(makeToken(ChainTokenType::RSHIFT, ">>"));
            else if (match('=')) tokens.push_back(makeToken(ChainTokenType::GT, ">=")); 
            else tokens.push_back(makeToken(ChainTokenType::GT, ">"));
            continue;
        }
        
        if (c == '=') { 
            advance(); 
            if (match('=')) tokens.push_back(makeToken(ChainTokenType::EQ_EQ, "=="));
            else if (match('>')) tokens.push_back(makeToken(ChainTokenType::FAT_ARROW, "=>"));
            else tokens.push_back(makeToken(ChainTokenType::ASSIGN, "=")); 
            continue; 
        }
        
        if (c == '+') {
            advance();
            if (match('+')) tokens.push_back(makeToken(ChainTokenType::PLUS_PLUS, "++"));
            else if (match('=')) tokens.push_back(makeToken(ChainTokenType::PLUS_EQ, "+=")); 
            else tokens.push_back(makeToken(ChainTokenType::PLUS, "+")); 
            continue;
        }
        
        if (c == '-') {
            advance();
            if (match('>')) tokens.push_back(makeToken(ChainTokenType::ARROW, "->"));
            else if (match('=')) tokens.push_back(makeToken(ChainTokenType::MINUS_EQ, "-=")); 
            else tokens.push_back(makeToken(ChainTokenType::MINUS, "-")); 
            continue;
        }
        
        if (c == '*') { 
            advance(); 
            if (match('=')) tokens.push_back(makeToken(ChainTokenType::STAR_EQ, "*="));
            else tokens.push_back(makeToken(ChainTokenType::STAR, "*")); 
            continue;
        }
        
        if (c == '/') { 
            advance(); 
            if (match('/')) { 
                skipComment();
                continue;
            }
            else if (match('=')) tokens.push_back(makeToken(ChainTokenType::SLASH_EQ, "/=")); 
            else tokens.push_back(makeToken(ChainTokenType::SLASH, "/")); 
            continue;
        }
        
        throw std::runtime_error("Unknown char: " + std::string(1, c));
    }
    tokens.push_back(makeToken(ChainTokenType::EOF_TOKEN));
    return tokens;
}
