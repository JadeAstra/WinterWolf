#pragma once

#include <string>
#include <vector>

#include "ast.h"
#include "lexer.h"

namespace ww {

// Recursive-descent parser. Statements end at a line break or ';'. A line break also stops
// an expression from continuing with '(', '[', binary '-', '++' or '--', the forms that could
// equally well start the next statement.
class Parser {
public:
    Parser(const std::vector<Token>& tokens, std::string file);
    ~Parser() { restoreSplits(0); }
    Parser(const Parser&) = delete;
    Parser& operator=(const Parser&) = delete;
    std::vector<StmtPtr> parseProgram();

private:
    const std::vector<Token>& toks_;
    // The function a `type ... where` declares beside it (D192), made from tokens of its own:
    // parseProgram puts it after the type.
    std::vector<StmtPtr> besides_;
    std::vector<std::unique_ptr<std::vector<Token>>> madeTokens_;
    void noneBesides(const Stmt& s);
    std::string file_;
    size_t p_ = 0;
    // Where the statement of the file's top level being parsed starts: a val there may be a
    // property of the file (fileProperty).
    size_t topStart_ = static_cast<size_t>(-1);
    int depth_ = 0;

    // True while parsing the condition of an `if`, `while` or `for`: a '{' there opens the
    // body, so it cannot also be a lambda passed to the call just before it. Parentheses and
    // brackets switch it off again for what they enclose.
    bool headerExpr_ = false;
    struct HeaderGuard;

    struct DepthGuard;

    const Token& peek() const { return toks_[p_]; }
    const Token& peekNext() const { return toks_[p_ + 1 < toks_.size() ? p_ + 1 : toks_.size() - 1]; }
    const Token& advance();
    bool check(TokenType type) const { return toks_[p_].type == type; }
    bool match(TokenType type);
    const Token& expect(TokenType type, const char* what);

    // Where only a name can come (after a '.', as the name of a member being declared, as the
    // name of an argument) a keyword is a name like any other: `token.class`, `Key.if`.
    static bool isKeyword(TokenType type);
    static bool isName(const Token& t) { return t.type == TokenType::Identifier || isKeyword(t.type); }
    const Token& expectName(const char* what);
    bool word(const char* text) const { return peek().type == TokenType::Identifier && peek().text == text; }
    bool nextWord(const char* text) const { return peekNext().type == TokenType::Identifier && peekNext().text == text; }
    CompileError error(const Token& at, const std::string& message) const;

    void endStatement();
    void skipSemicolons();
    Annotations annotations();
    StmtPtr extensionProperty();
    bool fileAccessorNext() const;
    StmtPtr fileProperty();
    StmtPtr extensionOperator();
    bool annotationNext() const;
    void attachAnnotations(Stmt& declared, Annotations written, const Token& at);
    static std::string jvmAnnotation(const std::string& name);

    StmtPtr declaration();
    StmtPtr externalDeclaration();
    TypeAnnotation optionalType();
    TypeAnnotation typeExpression();
    bool inUnion_ = false;  // reading the types of a union after the first: each stops at '|'
    TypeAnnotation checkedType(bool cast);
    bool tightNullable_ = false;     // after `is` and `as`, the '?' of a nullable type must touch the type
    bool adjacentToPrevious() const;
    // A '>' that ends type arguments may be the first of a token the lexer read whole: '>>' in
    // `List<List<int>>`, '>>=' in `Set<List<int>>= setOf()`. closeAngle takes that '>' off and
    // leaves the rest ('>', '>=') where the token was. The tokens belong to whoever made them
    // (the lexer's vector is hashed after parsing), so every token changed is logged with what
    // it was, and put back when the parser backs up past it and when parsing ends.
    struct Split {
        size_t at;
        Token was;
    };
    std::vector<Split> splits_;
    void closeAngle(const char* what);
    void restoreSplits(size_t keep);
    struct SplitGuard;
    const Token& sourceToken(size_t i) const;  // the token at i as the lexer made it
    // Inside an index's brackets, where a range may leave out an end: `items[1..]` (D147).
    int inIndex_ = 0;
    std::vector<TypeAnnotation> typeArgumentsRest();  // after '<': the type arguments and '>'
    std::vector<TypeParam> typeParameters();            // `<T, U : Bound>`; the '<' is next

    // The type parameters in reach, innermost last: a written type naming one is marked.
    // A class or function puts its type parameters in reach for as long as it lasts.
    std::vector<std::vector<std::string>> typeParamScopes_;
    struct TypeParamScope {
        Parser& parser;
        TypeParamScope(Parser& p, const std::vector<TypeParam>& params) : parser(p) {
            parser.typeParamScopes_.emplace_back();
            for (const TypeParam& t : params) parser.typeParamScopes_.back().push_back(t.name);
        }
        ~TypeParamScope() { parser.typeParamScopes_.pop_back(); }
    };
    bool isTypeParam(const std::string& name) const;
    bool typeArgumentsBeforeCall(std::vector<TypeAnnotation>& into);  // `f<int>(`: reads them if so
    std::unique_ptr<VarStmt> varDeclaration(bool isField);
    std::unique_ptr<VarStmt> constDeclaration(bool isField);
    bool nextIsObject_ = false;  // the class about to be parsed is `object Name`
    std::vector<std::string> destructuringPattern();
    void fieldAccessors(VarStmt& field);
    std::string jumpLabel();
    void addDataMembers(ClassStmt& s, const Token& at);
    StmtPtr classDeclaration(bool isEnum = false, bool isInterface = false, const Token* anonymous = nullptr);
    bool anonymousObjectNext() const;
    bool anonymousObjectAt(size_t at) const;
    bool inInterface_ = false;  // a method may be declared without a body
    bool externalBody_ = false;  // in `external object`: the C++ provides the methods
    bool abstractMember_ = false;  // so may the member being read now, which is marked abstract
    void classMember(ClassStmt& s, bool inStatic);
    void classMemberBody(ClassStmt& s, bool inStatic);
    std::unique_ptr<FunctionDecl> method();
    std::unique_ptr<FunctionDecl> accessor();
    std::string operatorName();
    std::unique_ptr<FunctionDecl> functionRest(std::string name, const Token& start);
    void parameterList(FunctionDecl& decl, const Token& start);
    void secondaryConstructor(ClassStmt& s);
    std::unique_ptr<BlockStmt> block();
    StmtPtr statement();
    StmtPtr ifStatement();
    void rejectLambdaInHeader(const char* keyword);

    ExprPtr parseSingleExpression();
    ExprPtr expression();
    ExprPtr assignment();
    ExprPtr ternary();
    ExprPtr logicalOr();
    ExprPtr logicalAnd();
    ExprPtr equality();
    ExprPtr comparison();
    ExprPtr elvis();
    ExprPtr infixCall();
    void throwsClause(std::vector<TypeAnnotation>& into);
    void checkInfix(const FunctionDecl& fn, bool member, const Token& at);
    ExprPtr range();
    ExprPtr indexPart();
    ExprPtr bitOr();
    ExprPtr bitXor();
    ExprPtr bitAnd();
    ExprPtr shift();
    ExprPtr additive();
    ExprPtr multiplicative();
    ExprPtr cast();
    ExprPtr unary();
    ExprPtr postfix(ExprPtr start = nullptr);
    ExprPtr primary();
    ExprPtr jumpExpression(const Token& keyword);
    ExprPtr whenExpression(const Token& keyword);
    bool startsExpression() const;
    ExprPtr mapLiteral(const Token& open);
    ExprPtr braceExpression(const Token& open);
    ExprPtr lambdaLiteral(const Token& open, bool hasParams);
    bool lambdaHasParams() const;
    bool startsMapEntry() const;
    bool trailingLambdaNext() const;
};

}  // namespace ww
