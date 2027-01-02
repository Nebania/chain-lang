#include "parser.h"
#include "types.h" 
#include <stdexcept>
#include <iostream>

Parser::Parser(const std::vector<Token>& t) : tokens(t), current(0) {}

const Token& Parser::peek() const { return tokens[current]; }
const Token& Parser::advance() { if (!isAtEnd()) current++; return tokens[current - 1]; }
bool Parser::match(ChainTokenType type) { 
    if (isAtEnd()) return false;
    if (peek().type == type) { advance(); return true; } 
    return false;
}
const Token& Parser::consume(ChainTokenType type, const std::string& err) { 
    if (match(type)) return tokens[current - 1]; 
    throw ChainError(peek().line, peek().column, err + " (Found: '" + peek().value + "')");
}
bool Parser::isAtEnd() const { return peek().type == ChainTokenType::EOF_TOKEN; }

std::unique_ptr<Program> Parser::parse() {
    auto program = std::make_unique<Program>();
    while (!isAtEnd()) {
        auto stmt = parseStatement();
        if (stmt) program->statements.push_back(std::move(stmt));
    }
    return program;
}

std::vector<std::unique_ptr<Expr>> Parser::parseArguments() {
    std::vector<std::unique_ptr<Expr>> args;
    if (match(ChainTokenType::LPAREN)) {
        if (peek().type != ChainTokenType::RPAREN) {
            do {
                args.push_back(parseExpression());
            } while (match(ChainTokenType::COMMA));
        }
        consume(ChainTokenType::RPAREN, "Expected ')' after arguments");
    }
    return args;
}

std::unique_ptr<Stmt> Parser::parseStatement() {
    while (peek().type == ChainTokenType::NEWLINE || peek().type == ChainTokenType::INDENT || peek().type == ChainTokenType::DEDENT) {
        advance();
        if (isAtEnd()) return nullptr;
    }
    
    if (match(ChainTokenType::CLEAR) || match(ChainTokenType::CLS)) return std::make_unique<ClearStmt>();
    if (match(ChainTokenType::CLASS)) return parseClass(); 
    if (match(ChainTokenType::IMPORT)) {
    std::string path = consume(ChainTokenType::STRING, "Expected file path (string) after import").value;
    return std::make_unique<ImportStmt>(path);
}

    if (match(ChainTokenType::MATCH)) {
        return parseMatch();
    }

    // --- EXTERN C++ PARSING LOGIC ---
    if (match(ChainTokenType::EXTERN)) {
        consume(ChainTokenType::STRING, "Expect language type after extern (e.g., \"c\")");
        std::string lang = previous().value;
        
        // Capture optional flags
        std::string flags = "";
        if (peek().type == ChainTokenType::STRING) {
            flags = advance().value; 
        }
        
        consume(ChainTokenType::LBRACE, "Expect '{' before extern code block");
        
        std::string rawCode = "";
        if (peek().type == ChainTokenType::STRING) {
            rawCode = advance().value;
        }
        
        consume(ChainTokenType::RBRACE, "Expect '}' after extern block");
        
        // Ensure there are 3 arguments here: lang, flags, rawCode
        return std::make_unique<ExternStmt>(lang, flags, rawCode);
    }
    // ---------------------------------

    if (match(ChainTokenType::SET)) 		return parseSet(); 
    if (match(ChainTokenType::APP)) 		return parseApp();
    if (match(ChainTokenType::RETURN)) 	return parseReturn(); 
    if (match(ChainTokenType::FOR)) 		return parseFor();
    if (match(ChainTokenType::WHILE)) 	return parseWhile(); 
    if (match(ChainTokenType::IF)) 		return parseIf(); 
    if (match(ChainTokenType::WINDOW)) 	return parseWindow();
    if (match(ChainTokenType::FUNC)) 	return parseFunc();
    if (match(ChainTokenType::CONNECT)) 	return parseConnect();
    if (match(ChainTokenType::TRY)) 		return parseTry(); 
    if (match(ChainTokenType::BREAK))	return std::make_unique<BreakStmt>();
    if (match(ChainTokenType::CONTINUE))	return std::make_unique<ContinueStmt>(); 
        
    if (match(ChainTokenType::SH)){
        auto command = consume(ChainTokenType::STRING, "Error: 'sh' needs string").value;
        return std::make_unique<PropertyStmt>("sh", command); 
    }

    if (peek().type == ChainTokenType::IDENTIFIER) {
        std::string name = advance().value;
        std::string method = "";
        bool isMethodCall = false;
        if (match(ChainTokenType::DOT)) {
            if (peek().type == ChainTokenType::CLEAR) {
                advance();
                method = "clear";
            } 
            
            else if (peek().type == ChainTokenType::CONNECT) {
				advance();
				method = "connect"; 
			}
            
            else if (peek().type == ChainTokenType::CLS) {
                advance();
                method = "cls";
            }
            else if (peek().type == ChainTokenType::INIT) {
                advance();
                method = "init";
            }
            else {
                method = consume(ChainTokenType::IDENTIFIER, "Expected method").value;
            }

            if (name == "time" || name == "math" || name == "io"   || 
                name == "os"   || name == "str"  || name == "list" ||
                name == "fs"   || name == "term" || name == "dict" ||
                name == "net"  || name == "audio"|| name == "gui"  ||
                name == "webview" || name == "thread" || name == "sync") { 
                
                name += "." + method;
                isMethodCall = false;
            } 
            else {
                isMethodCall = true;
            }
        }

        if (match(ChainTokenType::ASSIGN)) { 
            std::string fullName = name + (isMethodCall ? "." + method : "");
            auto value = parseExpression(); 
            return std::make_unique<SetStmt>(fullName, std::move(value));
        }

        // 2. Handle Increment (i++)
        if (match(ChainTokenType::PLUS_PLUS)) {
            std::string fullName = name + (isMethodCall ? "." + method : "");
            return std::make_unique<UpdateStmt>(fullName, "++"); 
        }

        // 3. Handle Print
        if (name == "print" && !isMethodCall) {
            std::vector<std::unique_ptr<Expr>> args;
            if (peek().type == ChainTokenType::LPAREN) args = parseArguments();
            else args.push_back(parseExpression()); 
            return std::make_unique<CallStmt>("print", std::move(args));
        }

        // 4. Handle Function/Method Call
        if (peek().type == ChainTokenType::LPAREN) {
             auto args = parseArguments();
             if (isMethodCall) {
                 auto objExpr = std::make_unique<VariableExpr>(name);
                 auto methodCall = std::make_unique<MethodCallExpr>(
                     std::move(objExpr),
                     method,
                     std::move(args)
                 );
                 return std::make_unique<ExprStmt>(std::move(methodCall));
             } else {
                 return std::make_unique<CallStmt>(name, std::move(args));
             }
        } else {
             std::vector<std::unique_ptr<Expr>> emptyArgs;
             return std::make_unique<CallStmt>(name, std::move(emptyArgs));
        }
    }
    
    if (!isAtEnd()) {
        throw ChainError(peek().line, peek().column, "Invalid syntax or unexpected token");
    }
    
    return nullptr;
}

std::unique_ptr<Expr> Parser::parseExpression() {
    return parseLogicOr();
}

std::unique_ptr<Expr> Parser::parseLogicOr() {
    auto left = parseLogicAnd();
    while (match(ChainTokenType::OR)) {
        auto right = parseLogicAnd();
        left = std::make_unique<BinaryExpr>('|', std::move(left), std::move(right));
    }
    return left;
}

std::unique_ptr<Expr> Parser::parseLogicAnd() {
    auto left = parseEquality();
    while (match(ChainTokenType::AND)) {
        auto right = parseEquality();
        left = std::make_unique<BinaryExpr>('&', std::move(left), std::move(right));
    }
    return left;
}

std::unique_ptr<Expr> Parser::parseEquality() {
    auto left = parseBitwise();
    while (match(ChainTokenType::LT) || match(ChainTokenType::GT) || 
           match(ChainTokenType::LE) || match(ChainTokenType::GE) || 
           match(ChainTokenType::EQ_EQ) || match(ChainTokenType::BANG_EQ)) {
               
        std::string opStr = tokens[current - 1].value;
        char op = opStr[0];
        if (opStr == "<=") op = '{'; // Map <= to {
        if (opStr == ">=") op = '}'; // Map >= to }
        if (opStr == "==") op = '=';
        if (opStr == "!=") op = '!';
        
        auto right = parseBitwise(); 
        left = std::make_unique<BinaryExpr>(op, std::move(left), std::move(right));
    }
    return left;
}

std::unique_ptr<Expr> Parser::parseBitwise() {
    auto left = parseAdditive(); 
    
    while (match(ChainTokenType::BIT_AND) || match(ChainTokenType::BIT_OR) || 
           match(ChainTokenType::XOR) || match(ChainTokenType::LSHIFT) || match(ChainTokenType::RSHIFT)) {
        
        ChainTokenType type = tokens[current - 1].type;
        char opCode = '?';
        if (type == ChainTokenType::BIT_AND) opCode = '&'; 
        if (type == ChainTokenType::BIT_OR)  opCode = '|';
        if (type == ChainTokenType::XOR)     opCode = '^';
        if (type == ChainTokenType::LSHIFT)  opCode = 'L'; 
        if (type == ChainTokenType::RSHIFT)  opCode = 'R'; 
        
        auto right = parseAdditive();
        left = std::make_unique<BinaryExpr>(opCode, std::move(left), std::move(right));
    }
    return left;
}

std::unique_ptr<Expr> Parser::parseAdditive() {
    auto left = parseTerm();
    while (match(ChainTokenType::PLUS) || match(ChainTokenType::MINUS)) {
        char op = tokens[current - 1].value[0];
        auto right = parseTerm(); 
        left = std::make_unique<BinaryExpr>(op, std::move(left), std::move(right));
    }
    return left;
}

std::unique_ptr<Expr> Parser::parseTerm() {
    auto left = parseUnary();
    while (match(ChainTokenType::STAR) || match(ChainTokenType::SLASH) || match(ChainTokenType::MOD)) {
        char op = tokens[current - 1].value[0];
        auto right = parseUnary();
        left = std::make_unique<BinaryExpr>(op, std::move(left), std::move(right));
    }
    return left;
}

std::unique_ptr<Expr> Parser::parseUnary() {
    if (match(ChainTokenType::MINUS)) {
        auto right = parseUnary();
        return std::make_unique<BinaryExpr>('-', std::make_unique<NumberExpr>(0), std::move(right));
    }
    return parsePostfix();
}

std::unique_ptr<Expr> Parser::parsePostfix() {
    auto expr = parsePrimary();
    while (true) {
        if (match(ChainTokenType::LBRACKET)) {
            auto index = parseExpression();
            consume(ChainTokenType::RBRACKET, "Expected ']' after index");
            expr = std::make_unique<IndexExpr>(std::move(expr), std::move(index));
        } 
        else if (match(ChainTokenType::DOT)) {
            std::string name;

            if (match(ChainTokenType::INIT)) {
                name = "init";
            } else {
                name = consume(ChainTokenType::IDENTIFIER, "Expected property name").value;
            }
            expr = std::make_unique<GetExpr>(std::move(expr), name);
        }
        else if (match(ChainTokenType::LPAREN)) {
            if (auto getExpr = dynamic_cast<GetExpr*>(expr.get())) {
                std::vector<std::unique_ptr<Expr>> args;
                if (peek().type != ChainTokenType::RPAREN) {
                    do { args.push_back(parseExpression());
                    } while (match(ChainTokenType::COMMA));
                }
                consume(ChainTokenType::RPAREN, "Expected ')'");
                expr = std::make_unique<MethodCallExpr>(
                    std::move(getExpr->object), 
                    getExpr->name, 
                    std::move(args)
                );
            } else {
                throw std::runtime_error("Invalid call target.");
            }
        }
        else {
            break;
        }
    }
    return expr;
}

#define SKIP_IGNORE \
    while (peek().type == ChainTokenType::NEWLINE || \
           peek().type == ChainTokenType::INDENT || \
           peek().type == ChainTokenType::DEDENT) { advance(); }

std::unique_ptr<Expr> Parser::parsePrimary() {
    if (match(ChainTokenType::THIS_CL)) return std::make_unique<ThisExpr>(tokens[current - 1]);
    
    if (match(ChainTokenType::FUNC)) {
        return std::make_unique<LambdaExpr>(parseFunc());
    }

    if (match(ChainTokenType::NEW)) {
        std::string className = consume(ChainTokenType::IDENTIFIER, "Expected class name").value;
        consume(ChainTokenType::LPAREN, "Expected '(' after class name");
        std::vector<std::unique_ptr<Expr>> args;
        if (peek().type != ChainTokenType::RPAREN) {
            do {
                args.push_back(parseExpression());
            } while (match(ChainTokenType::COMMA));
        }
        consume(ChainTokenType::RPAREN, "Expected ')' after arguments");
        return std::make_unique<NewExpr>(className, std::move(args));
    }
	
    if (match(ChainTokenType::TOKEN_NUM)) return std::make_unique<NumberExpr>(std::stoi(tokens[current - 1].value));
    if (match(ChainTokenType::TOKEN_FLOAT)) return std::make_unique<FloatExpr>(std::stod(tokens[current - 1].value));
    if (match(ChainTokenType::STRING)) return std::make_unique<StringExpr>(tokens[current - 1].value);
    if (match(ChainTokenType::CHAR_TOKEN)) return std::make_unique<CharExpr>(tokens[current - 1].value[0]);
    if (match(ChainTokenType::TRUE_CL)) return std::make_unique<BoolExpr>(true);
    if (match(ChainTokenType::FALSE_CL)) return std::make_unique<BoolExpr>(false);
    
    if (match(ChainTokenType::LBRACKET)) {
        std::vector<std::unique_ptr<Expr>> elements;
        SKIP_IGNORE 
        if (peek().type != ChainTokenType::RBRACKET) {
            do {
                SKIP_IGNORE 
                elements.push_back(parseExpression());
                SKIP_IGNORE 
            } while (match(ChainTokenType::COMMA));
        }
        SKIP_IGNORE 
        consume(ChainTokenType::RBRACKET, "Expected ']'");
        return std::make_unique<ArrayExpr>(std::move(elements));
    }

    if (match(ChainTokenType::LBRACE)) {
        std::vector<std::pair<std::unique_ptr<Expr>, std::unique_ptr<Expr>>> pairs;
        SKIP_IGNORE 
        if (peek().type != ChainTokenType::RBRACE) {
            do {
                SKIP_IGNORE 
                auto key = parseExpression();
                consume(ChainTokenType::COLON, "Expected ':'");
                SKIP_IGNORE 
                auto value = parseExpression();
                pairs.push_back({std::move(key), std::move(value)});
                SKIP_IGNORE 
            } while (match(ChainTokenType::COMMA));
        }
        SKIP_IGNORE 
        consume(ChainTokenType::RBRACE, "Expected '}'");
        return std::make_unique<DictExpr>(std::move(pairs));
    }

    if (peek().type == ChainTokenType::IDENTIFIER) {
        
        std::string name = advance().value;
        if (match(ChainTokenType::DOT)) {
            std::string method = "";
            if (peek().type == ChainTokenType::CONNECT) {
                advance();
                method = "connect"; 
            }
            else if (peek().type == ChainTokenType::CLEAR) {
                advance();
                method = "clear";
            }
            else if (peek().type == ChainTokenType::CLS) {
                advance();
                method = "cls";
            }
            else {
                method = consume(ChainTokenType::IDENTIFIER, "Expected method").value;
            }

            if (name == "time" || name == "math" || name == "io"   || 
                name == "os"   || name == "str"  || name == "list" ||
                name == "fs"   || name == "term" || name == "dict" ||
                name == "net"  || name == "audio"|| name == "gui"  ||
                name == "webview" || name == "thread" || name == "sync") {
                
                name += "." + method; 
                if (peek().type == ChainTokenType::LPAREN) {
                    auto args = parseArguments();
                    return std::make_unique<CallExpr>(name, std::move(args));
                }
                return std::make_unique<VariableExpr>(name);
            } 
            else {
                auto objExpr = std::make_unique<VariableExpr>(name);
                return std::make_unique<GetExpr>(std::move(objExpr), method);
            }
        }
        
        if (peek().type == ChainTokenType::LPAREN) {
            auto args = parseArguments();
            return std::make_unique<CallExpr>(name, std::move(args));
        }
        return std::make_unique<VariableExpr>(name);
    }
    
    if (match(ChainTokenType::LPAREN)) {
        auto expr = parseExpression();
        consume(ChainTokenType::RPAREN, "Butuh ')'");
        return expr;
    }
    throw std::runtime_error("Unknown token: " + peek().value);
}

std::unique_ptr<Stmt> Parser::parseSet() {
    auto target = parsePostfix(); 
    ChainTokenType opType = peek().type; 
    if (opType != ChainTokenType::ASSIGN && 
        opType != ChainTokenType::PLUS_EQ && opType != ChainTokenType::MINUS_EQ &&
        opType != ChainTokenType::STAR_EQ && opType != ChainTokenType::SLASH_EQ &&
        opType != ChainTokenType::MOD_EQ) { 
        throw std::runtime_error("Expected assignment operator ('=', '+=', '-=', etc)");
    }
    
    advance(); 
    auto value = parseExpression(); 
    if (opType != ChainTokenType::ASSIGN) {
        char mathOp = '+';
        if (opType == ChainTokenType::MINUS_EQ) mathOp = '-';
        if (opType == ChainTokenType::STAR_EQ)  mathOp = '*';
        if (opType == ChainTokenType::SLASH_EQ) mathOp = '/';
        if (opType == ChainTokenType::MOD_EQ)   mathOp = '%';
        
        std::unique_ptr<Expr> leftSide = nullptr;
        if (auto v = dynamic_cast<VariableExpr*>(target.get())) {
            leftSide = std::make_unique<VariableExpr>(v->name);
        } 
        else {
             throw std::runtime_error("Compound assignment currently supports simple variables only.");
        }
        value = std::make_unique<BinaryExpr>(mathOp, std::move(leftSide), std::move(value));
    }
    if (auto varExpr = dynamic_cast<VariableExpr*>(target.get())) {
        return std::make_unique<SetStmt>(varExpr->name, std::move(value));
    } 
    else if (auto getExpr = dynamic_cast<GetExpr*>(target.get())) {
        auto setExpr = std::make_unique<SetExpr>(
            std::move(getExpr->object),
            getExpr->name,
            std::move(value)
        );
        return std::make_unique<ExprStmt>(std::move(setExpr));
    }
    else if (auto idxExpr = dynamic_cast<IndexExpr*>(target.get())) {
        return std::make_unique<SetIndexStmt>(
            std::move(idxExpr->object), 
            std::move(idxExpr->index),  
            std::move(value)            
        );
    }

    throw std::runtime_error("Invalid assignment target.");
}


std::unique_ptr<Stmt> Parser::parseWhile() {
    auto condition = parseExpression();
    auto stmt = std::make_unique<WhileStmt>(std::move(condition));

    if (match(ChainTokenType::LBRACE)) {
        while (peek().type != ChainTokenType::RBRACE && !isAtEnd()) {
            if (peek().type == ChainTokenType::NEWLINE || peek().type == ChainTokenType::INDENT || peek().type == ChainTokenType::DEDENT) {
                advance(); continue;
            }
            auto s = parseStatement();
            if (s) stmt->body.push_back(std::move(s));
        }
        consume(ChainTokenType::RBRACE, "Expected '}' after while block");
    } else {
        consume(ChainTokenType::NEWLINE, "Expected newline after while condition");
        consume(ChainTokenType::INDENT, "Expected indent");
        while (!match(ChainTokenType::DEDENT) && !isAtEnd()) {
            if (peek().type == ChainTokenType::NEWLINE) { advance(); continue; }
            auto s = parseStatement();
            if (s) stmt->body.push_back(std::move(s));
        }
    }
    return stmt;
}

std::unique_ptr<AppDecl> Parser::parseApp() {
    std::string name;
    if (peek().type == ChainTokenType::IDENTIFIER || peek().type == ChainTokenType::STRING) name = advance().value;
    else throw std::runtime_error("Error: App-name must be word");
    consume(ChainTokenType::NEWLINE, "Newline needed");
    consume(ChainTokenType::INDENT, "Indent needed");
    auto app = std::make_unique<AppDecl>(name);
    while (!match(ChainTokenType::DEDENT) && !isAtEnd()) {
        auto stmt = parseStatement(); if (stmt) app->body.push_back(std::move(stmt));
    }
    return app;
}

std::unique_ptr<Stmt> Parser::parseIf() {
    auto condition = parseExpression();
    auto stmt = std::make_unique<IfStmt>(std::move(condition));
    if (match(ChainTokenType::LBRACE)) {
        while (peek().type != ChainTokenType::RBRACE && !isAtEnd()) {
            if (peek().type == ChainTokenType::NEWLINE || peek().type == ChainTokenType::INDENT || peek().type == ChainTokenType::DEDENT) {
                advance(); continue;
            }
            auto s = parseStatement();
            if (s) stmt->thenBranch.push_back(std::move(s));
        }
        consume(ChainTokenType::RBRACE, "Expected '}' after if block");
    } else {
        consume(ChainTokenType::NEWLINE, "Expected newline after if condition");
        consume(ChainTokenType::INDENT, "Expected indent");
        while (!match(ChainTokenType::DEDENT) && !isAtEnd()) {
            if (peek().type == ChainTokenType::NEWLINE) { advance(); continue; }
            auto s = parseStatement();
            if (s) stmt->thenBranch.push_back(std::move(s));
        }
    }
    while (peek().type == ChainTokenType::NEWLINE) advance(); 

    if (match(ChainTokenType::ELIF)) {
        stmt->elseBranch.push_back(parseIf());
    } 
    else if (match(ChainTokenType::ELSE)) {
        if (match(ChainTokenType::LBRACE)) {
            while (peek().type != ChainTokenType::RBRACE && !isAtEnd()) {
                if (peek().type == ChainTokenType::NEWLINE || peek().type == ChainTokenType::INDENT || peek().type == ChainTokenType::DEDENT) {
                    advance(); continue;
                }
                auto s = parseStatement();
                if (s) stmt->elseBranch.push_back(std::move(s));
            }
            consume(ChainTokenType::RBRACE, "Expected '}' after else block");
        } else {
            consume(ChainTokenType::NEWLINE, "Expected newline after else");
            consume(ChainTokenType::INDENT, "Expected indent");
            while (!match(ChainTokenType::DEDENT) && !isAtEnd()) {
                if (peek().type == ChainTokenType::NEWLINE) { advance(); continue; }
                auto s = parseStatement();
                if (s) stmt->elseBranch.push_back(std::move(s));
            }
        }
    }
    return stmt;
}

std::unique_ptr<Stmt> Parser::parseFor() {
    auto iteratorName = consume(ChainTokenType::IDENTIFIER, "Expected iterator variable").value;
    consume(ChainTokenType::IN_CL, "Expected 'in' after iterator");
    auto collection = parseExpression();
    
    auto forStmt = std::make_unique<ForStmt>(iteratorName, std::move(collection));

    if (match(ChainTokenType::LBRACE)) {
        while (peek().type != ChainTokenType::RBRACE && !isAtEnd()) {
            if (peek().type == ChainTokenType::NEWLINE || peek().type == ChainTokenType::INDENT || peek().type == ChainTokenType::DEDENT) {
                advance(); continue;
            }
            auto s = parseStatement();
            if (s) forStmt->body.push_back(std::move(s));
        }
        consume(ChainTokenType::RBRACE, "Expected '}' after for block");
    } else {
        consume(ChainTokenType::NEWLINE, "Expected newline");
        consume(ChainTokenType::INDENT, "Expected indent");
        while (!match(ChainTokenType::DEDENT) && !isAtEnd()) {
            if (peek().type == ChainTokenType::NEWLINE) { advance(); continue; }
            auto s = parseStatement();
            if (s) forStmt->body.push_back(std::move(s));
        }
    }
    return forStmt;
}

std::unique_ptr<WindowDecl> Parser::parseWindow() {
    auto name = consume(ChainTokenType::IDENTIFIER, "Expected window name").value;
    consume(ChainTokenType::NEWLINE, "Expected newline");
    consume(ChainTokenType::INDENT, "Expected indent");
    auto window = std::make_unique<WindowDecl>(name);
    while (!match(ChainTokenType::DEDENT) && !isAtEnd()) {
        auto stmt = parseStatement();
        if (stmt) window->body.push_back(std::move(stmt));
    }
    return window;
}

std::unique_ptr<FuncDecl> Parser::parseFunc() {
    std::string name = "";
    if (peek().type != ChainTokenType::LPAREN) { 
        if (match(ChainTokenType::INIT)) name = "init";
        else name = consume(ChainTokenType::IDENTIFIER, "Expected func name").value;
    }
    
    std::vector<std::string> params;
    auto func = std::make_unique<FuncDecl>(name, params); 
    
    if (match(ChainTokenType::LPAREN)) {
        if (peek().type != ChainTokenType::RPAREN) {
            do { 
                std::string paramName = consume(ChainTokenType::IDENTIFIER, "Expected param").value;
                func->params.push_back(paramName);

                if (match(ChainTokenType::COLON)) {
                    func->paramTypes.push_back(consume(ChainTokenType::IDENTIFIER, "Expected type").value);
                } else {
                    func->paramTypes.push_back("Any");
                }
            } while (match(ChainTokenType::COMMA));
        }
        consume(ChainTokenType::RPAREN, "Expected ')'");
    }

    if (match(ChainTokenType::ARROW)) {
        func->returnType = consume(ChainTokenType::IDENTIFIER, "Expected return type").value;
    }

    if (match(ChainTokenType::LBRACE)) {
        while (peek().type != ChainTokenType::RBRACE && !isAtEnd()) {
            if (peek().type == ChainTokenType::NEWLINE || peek().type == ChainTokenType::INDENT || peek().type == ChainTokenType::DEDENT) { advance(); continue; }
            auto stmt = parseStatement();
            if (stmt) func->body.push_back(std::move(stmt));
        }
        consume(ChainTokenType::RBRACE, "Expected '}'");
    } else {
        consume(ChainTokenType::NEWLINE, "Expected newline");
        consume(ChainTokenType::INDENT, "Expected indent");
        while (!match(ChainTokenType::DEDENT) && !isAtEnd()) {
            auto stmt = parseStatement();
            if (stmt) func->body.push_back(std::move(stmt));
        }
    }
    return func;
}

std::unique_ptr<Stmt> Parser::parseClass() {
    std::string name = consume(ChainTokenType::IDENTIFIER, "Expected class name").value;
    
    std::string superclass = "";
    if (match(ChainTokenType::COLON)) { 
        superclass = consume(ChainTokenType::IDENTIFIER, "Expected superclass name").value;
    }
    
    consume(ChainTokenType::LBRACE, "Expected '{'");
    std::vector<std::unique_ptr<FuncDecl>> methods;
    
    while (peek().type != ChainTokenType::RBRACE && !isAtEnd()) {
        if (peek().type == ChainTokenType::NEWLINE || peek().type == ChainTokenType::INDENT || peek().type == ChainTokenType::DEDENT) {
            advance();
            continue;
        }
        
        if (match(ChainTokenType::FUNC) || peek().type == ChainTokenType::INIT) { 
            methods.push_back(parseFunc()); 
        } else { 
            advance(); 
        }
    }
    consume(ChainTokenType::RBRACE, "Expected '}'");
    return std::make_unique<ClassDecl>(name, superclass, std::move(methods));
}

std::unique_ptr<ConnectStmt> Parser::parseConnect() {
    auto source = consume(ChainTokenType::IDENTIFIER, "Expected source").value;
    consume(ChainTokenType::DOT, "Expected dot");
    auto event = consume(ChainTokenType::IDENTIFIER, "Expected event").value;
    consume(ChainTokenType::ARROW, "Expected arrow");
    auto target = consume(ChainTokenType::IDENTIFIER, "Expected target").value;
    return std::make_unique<ConnectStmt>(source, event, target);
}

std::unique_ptr<Stmt> Parser::parseReturn() {
    std::unique_ptr<Expr> value = nullptr;
    if (peek().type != ChainTokenType::NEWLINE && peek().type != ChainTokenType::DEDENT && peek().type != ChainTokenType::EOF_TOKEN) { 
         value = parseExpression();
    }
    if (!isAtEnd() && peek().type == ChainTokenType::NEWLINE) advance();
    return std::make_unique<ReturnStmt>(std::move(value));
}

std::unique_ptr<Stmt> Parser::parseTry() {
    consume(ChainTokenType::LBRACE, "Expected '{' after try");
    std::vector<std::unique_ptr<Stmt>> tryBody;
    
    while (peek().type != ChainTokenType::RBRACE && !isAtEnd()) {
        if (peek().type == ChainTokenType::NEWLINE || peek().type == ChainTokenType::INDENT || peek().type == ChainTokenType::DEDENT) {
            advance(); continue;
        }
        auto s = parseStatement();
        if (s) tryBody.push_back(std::move(s));
    }
    consume(ChainTokenType::RBRACE, "Expected '}' after try block");

    while (peek().type == ChainTokenType::NEWLINE || peek().type == ChainTokenType::INDENT || peek().type == ChainTokenType::DEDENT) {
        advance();
    }

    consume(ChainTokenType::CATCH, "Expected 'catch' after try block");
    consume(ChainTokenType::LPAREN, "Expected '(' after catch");
    std::string errorVar = consume(ChainTokenType::IDENTIFIER, "Expected error variable name").value;
    consume(ChainTokenType::RPAREN, "Expected ')' after error variable");
    
    consume(ChainTokenType::LBRACE, "Expected '{' after catch condition");
    std::vector<std::unique_ptr<Stmt>> catchBody;
    
    while (peek().type != ChainTokenType::RBRACE && !isAtEnd()) {
        if (peek().type == ChainTokenType::NEWLINE || peek().type == ChainTokenType::INDENT || peek().type == ChainTokenType::DEDENT) {
            advance(); continue;
        }
        auto s = parseStatement();
        if (s) catchBody.push_back(std::move(s));
    }
    consume(ChainTokenType::RBRACE, "Expected '}' after catch block");

    return std::make_unique<TryStmt>(std::move(tryBody), std::move(catchBody), errorVar);
}

std::unique_ptr<Stmt> Parser::parseMatch() {
    auto value = parseExpression();
    consume(ChainTokenType::LBRACE, "Expected '{' after match value");
    
    std::vector<MatchCase> cases;
    while (peek().type != ChainTokenType::RBRACE && !isAtEnd()) {
        if (peek().type == ChainTokenType::NEWLINE || peek().type == ChainTokenType::INDENT || peek().type == ChainTokenType::DEDENT) {
            advance();
            continue;
        }
        
        MatchCase mCase;
        if (peek().type == ChainTokenType::IDENTIFIER && peek().value == "_") {
            advance(); 
            mCase.pattern = nullptr; 
        } else {
            mCase.pattern = parseExpression();
        }
        
        consume(ChainTokenType::FAT_ARROW, "Expected '=>' in match case");

        if (match(ChainTokenType::LBRACE)) {
            while (peek().type != ChainTokenType::RBRACE && !isAtEnd()) {
                if (peek().type == ChainTokenType::NEWLINE || peek().type == ChainTokenType::INDENT || peek().type == ChainTokenType::DEDENT) {
                    advance();
                    continue;
                }
                mCase.body.push_back(parseStatement());
            }
            consume(ChainTokenType::RBRACE, "Expected '}' after match case block");
        } else {
            mCase.body.push_back(parseStatement());
        }
        cases.push_back(std::move(mCase));
    }
    consume(ChainTokenType::RBRACE, "Expected '}' after match block");
    return std::make_unique<MatchStmt>(std::move(value), std::move(cases));
}
