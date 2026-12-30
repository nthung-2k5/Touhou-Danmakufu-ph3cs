// Lexer and recursive-descent parser for bullet programs. The grammar is the one in the specification's Grammar section.

#include "danmakufu/bullet/Ast.hpp"

#include <charconv>
#include <cstdlib>
#include <optional>
#include <unordered_set>

namespace danmakufu::bullet::ast {
namespace {
enum class Tok : uint8_t { End, Ident, Int, Float, String, Punct };

struct Token {
  Tok kind = Tok::End;
  std::string text;
  Pos pos;
  int64_t intValue = 0;
  float floatValue = 0;
};

const std::unordered_set<std::string_view> &reservedWords() {
  static const std::unordered_set<std::string_view> words{"while",   "do",   "switch", "case", "struct", "in",   "out",
                                                          "inout",   "discard", "vec4", "mat2", "mat3",  "mat4"};
  return words;
}

struct SyntaxError {
  Pos pos;
  std::string message;
};

class Lexer {
public:
  Lexer(std::string_view source, std::vector<ParseError> &errors) : m_src(source), m_errors(errors) {}

  std::vector<Token> run() {
    std::vector<Token> tokens;
    while (true) {
      skipSpace();
      Token token;
      token.pos = {m_line, m_column};
      if (m_i >= m_src.size()) {
        tokens.push_back(token);
        return tokens;
      }
      const char c = m_src[m_i];
      if (isIdentStart(c)) {
        size_t start = m_i;
        while (m_i < m_src.size() && isIdentPart(m_src[m_i])) advance();
        token.kind = Tok::Ident;
        token.text = std::string(m_src.substr(start, m_i - start));
      } else if (isDigit(c) || (c == '.' && m_i + 1 < m_src.size() && isDigit(m_src[m_i + 1]))) {
        number(token);
      } else if (c == '"') {
        string(token);
      } else {
        punct(token);
      }
      tokens.push_back(std::move(token));
    }
  }

private:
  static bool isDigit(char c) { return c >= '0' && c <= '9'; }
  static bool isIdentStart(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
  static bool isIdentPart(char c) { return isIdentStart(c) || isDigit(c); }

  void advance() {
    if (m_src[m_i] == '\n') {
      ++m_line;
      m_column = 1;
    } else {
      ++m_column;
    }
    ++m_i;
  }

  void skipSpace() {
    while (m_i < m_src.size()) {
      const char c = m_src[m_i];
      if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
        advance();
      } else if (c == '/' && m_i + 1 < m_src.size() && m_src[m_i + 1] == '/') {
        while (m_i < m_src.size() && m_src[m_i] != '\n') advance();
      } else if (c == '/' && m_i + 1 < m_src.size() && m_src[m_i + 1] == '*') {
        const Pos start{m_line, m_column};
        advance();
        advance();
        while (m_i < m_src.size() && !(m_src[m_i] == '*' && m_i + 1 < m_src.size() && m_src[m_i + 1] == '/')) advance();
        if (m_i >= m_src.size()) {
          m_errors.push_back({start, "unterminated comment"});
          return;
        }
        advance();
        advance();
      } else {
        return;
      }
    }
  }

  void number(Token &token) {
    const size_t start = m_i;
    bool isFloat = false;
    if (m_src[m_i] == '0' && m_i + 1 < m_src.size() && (m_src[m_i + 1] == 'x' || m_src[m_i + 1] == 'X')) {
      advance();
      advance();
      const size_t digits = m_i;
      while (m_i < m_src.size() && std::isxdigit(static_cast<unsigned char>(m_src[m_i]))) advance();
      uint64_t value = 0;
      const auto [ptr, ec] = std::from_chars(m_src.data() + digits, m_src.data() + m_i, value, 16);
      if (ec != std::errc{} || digits == m_i || value > 0xFFFFFFFFull) {
        m_errors.push_back({token.pos, "invalid hex literal"});
      }
      token.kind = Tok::Int;
      token.intValue = static_cast<int64_t>(static_cast<int32_t>(static_cast<uint32_t>(value)));
      token.text = std::string(m_src.substr(start, m_i - start));
      return;
    }
    while (m_i < m_src.size() && isDigit(m_src[m_i])) advance();
    if (m_i < m_src.size() && m_src[m_i] == '.') {
      isFloat = true;
      advance();
      while (m_i < m_src.size() && isDigit(m_src[m_i])) advance();
    }
    if (m_i < m_src.size() && (m_src[m_i] == 'e' || m_src[m_i] == 'E')) {
      size_t save = m_i;
      int saveLine = m_line, saveColumn = m_column;
      advance();
      if (m_i < m_src.size() && (m_src[m_i] == '+' || m_src[m_i] == '-')) advance();
      if (m_i < m_src.size() && isDigit(m_src[m_i])) {
        isFloat = true;
        while (m_i < m_src.size() && isDigit(m_src[m_i])) advance();
      } else {
        m_i = save;
        m_line = saveLine;
        m_column = saveColumn;
      }
    }
    const std::string_view digits = m_src.substr(start, m_i - start);
    if (m_i < m_src.size() && (m_src[m_i] == 'f' || m_src[m_i] == 'F')) {
      isFloat = true;
      advance();
    }
    token.text = std::string(m_src.substr(start, m_i - start));
    if (isFloat) {
      // strtod on a copy: from_chars for floats is missing from some standard libraries the engine builds with
      const std::string copy(digits);
      token.kind = Tok::Float;
      token.floatValue = static_cast<float>(std::strtod(copy.c_str(), nullptr));
    } else {
      uint64_t value = 0;
      const auto [ptr, ec] = std::from_chars(digits.data(), digits.data() + digits.size(), value);
      if (ec != std::errc{} || value > 2147483648ull) m_errors.push_back({token.pos, "integer literal out of range"});
      token.kind = Tok::Int;
      token.intValue = static_cast<int64_t>(value);
    }
    if (m_i < m_src.size() && isIdentPart(m_src[m_i])) m_errors.push_back({token.pos, "invalid number"});
  }

  void string(Token &token) {
    advance();
    std::string value;
    while (m_i < m_src.size() && m_src[m_i] != '"' && m_src[m_i] != '\n') {
      if (m_src[m_i] == '\\' && m_i + 1 < m_src.size() && (m_src[m_i + 1] == '"' || m_src[m_i + 1] == '\\')) advance();
      value += m_src[m_i];
      advance();
    }
    if (m_i >= m_src.size() || m_src[m_i] != '"') {
      m_errors.push_back({token.pos, "unterminated string"});
    } else {
      advance();
    }
    token.kind = Tok::String;
    token.text = std::move(value);
  }

  void punct(Token &token) {
    static constexpr std::string_view twoChar[] = {"+=", "-=", "*=", "/=", "==", "!=", "<=", ">=", "&&", "||", "++", "--"};
    token.kind = Tok::Punct;
    if (m_i + 1 < m_src.size()) {
      const std::string_view two = m_src.substr(m_i, 2);
      for (const std::string_view candidate : twoChar) {
        if (two == candidate) {
          token.text = std::string(two);
          advance();
          advance();
          return;
        }
      }
    }
    static constexpr std::string_view single = "+-*/%=<>!?:(){}[],;.";
    const char c = m_src[m_i];
    if (single.find(c) == std::string_view::npos) {
      m_errors.push_back({token.pos, std::string("unexpected character '") + c + "'"});
      advance();
      token.text = "?invalid";
      return;
    }
    token.text = std::string(1, c);
    advance();
  }

  std::string_view m_src;
  std::vector<ParseError> &m_errors;
  size_t m_i = 0;
  int m_line = 1;
  int m_column = 1;
};

std::optional<ValueType> typeFromName(const std::string_view name) {
  if (name == "float") return ValueType::Float;
  if (name == "int") return ValueType::Int;
  if (name == "bool") return ValueType::Bool;
  if (name == "vec2") return ValueType::Vec2;
  if (name == "vec3") return ValueType::Vec3;
  if (name == "style") return ValueType::Style;
  if (name == "void") return ValueType::Void;
  return std::nullopt;
}

class Parser {
public:
  Parser(std::vector<Token> tokens, std::vector<ParseError> &errors) : m_tokens(std::move(tokens)), m_errors(errors) {}

  Program run() {
    Program program;
    try {
      expectWord("bullet_type", "a program starts with `bullet_type motion;`");
      const Token kind = take();
      if (kind.kind == Tok::Ident && kind.text == "motion") {
        program.kind = ProgramKind::Motion;
      } else if (kind.kind == Tok::Ident && kind.text == "laser") {
        program.kind = ProgramKind::Laser;
      } else {
        throw SyntaxError{kind.pos, "the program kind is `motion` or `laser`"};
      }
      expect(";");
    } catch (const SyntaxError &error) {
      m_errors.push_back({error.pos, error.message});
      syncTopLevel();
    }
    while (peek().kind != Tok::End) {
      try {
        topLevel(program);
      } catch (const SyntaxError &error) {
        m_errors.push_back({error.pos, error.message});
        syncTopLevel();
      }
    }
    return program;
  }

private:
  const Token &peek(size_t ahead = 0) const {
    const size_t i = std::min(m_i + ahead, m_tokens.size() - 1);
    return m_tokens[i];
  }

  Token take() {
    Token token = peek();
    if (m_i < m_tokens.size() - 1) ++m_i;
    return token;
  }

  bool isPunct(std::string_view text, size_t ahead = 0) const {
    const Token &token = peek(ahead);
    return token.kind == Tok::Punct && token.text == text;
  }

  bool isWord(std::string_view text, size_t ahead = 0) const {
    const Token &token = peek(ahead);
    return token.kind == Tok::Ident && token.text == text;
  }

  bool accept(std::string_view text) {
    if (!isPunct(text)) return false;
    take();
    return true;
  }

  static std::string describe(const Token &token) {
    switch (token.kind) {
    case Tok::End: return "the end of the file";
    case Tok::String: return "a string";
    default: return "'" + token.text + "'";
    }
  }

  void expect(std::string_view text) {
    if (!accept(text)) throw SyntaxError{peek().pos, "expected '" + std::string(text) + "', found " + describe(peek())};
  }

  void expectWord(std::string_view word, const std::string &message) {
    if (!isWord(word)) throw SyntaxError{peek().pos, message};
    take();
  }

  std::string identifier(const char *what) {
    const Token &token = peek();
    if (token.kind != Tok::Ident) throw SyntaxError{token.pos, std::string("expected ") + what + ", found " + describe(token)};
    if (reservedWords().contains(token.text)) throw SyntaxError{token.pos, "'" + token.text + "' is reserved"};
    return take().text;
  }

  void syncTopLevel() {
    // Skip to the end of the current declaration or function
    int depth = 0;
    while (peek().kind != Tok::End) {
      const Token token = take();
      if (token.kind != Tok::Punct) continue;
      if (token.text == "{") ++depth;
      if (token.text == "}" && --depth <= 0) return;
      if (token.text == ";" && depth == 0) return;
    }
  }

  void syncStatement() {
    int depth = 0;
    while (peek().kind != Tok::End) {
      if (depth == 0 && isPunct("}")) return;
      const Token token = take();
      if (token.kind != Tok::Punct) continue;
      if (token.text == "{") ++depth;
      if (token.text == "}") --depth;
      if (token.text == ";" && depth == 0) return;
      if (token.text == "}" && depth == 0) return;
    }
  }

  void topLevel(Program &program) {
    const Token &token = peek();
    if (token.kind != Tok::Ident) throw SyntaxError{token.pos, "expected a declaration or a function, found " + describe(token)};
    Decl decl;
    decl.pos = token.pos;
    if (token.text == "const") {
      take();
      decl.kind = DeclKind::Const;
      decl.type = valueType(true);
      decl.name = identifier("a name");
      expect("=");
      decl.value = expression();
      expect(";");
      program.decls.push_back(std::move(decl));
      return;
    }
    if (token.text == "uniform") {
      take();
      decl.kind = DeclKind::Uniform;
      decl.type = valueType(true);
      decl.name = identifier("a name");
      if (accept(":")) {
        expectWord("group", "the only uniform hint is `: group`");
        decl.group = true;
      }
      if (accept("=")) decl.value = expression();
      expect(";");
      program.decls.push_back(std::move(decl));
      return;
    }
    if (token.text == "state") {
      take();
      decl.kind = DeclKind::State;
      decl.type = valueType(false);
      decl.name = identifier("a name");
      expect(";");
      program.decls.push_back(std::move(decl));
      return;
    }
    if (token.text == "program") {
      take();
      decl.kind = DeclKind::ProgramRef;
      decl.type = ValueType::Program;
      decl.name = identifier("a name");
      expect("=");
      if (peek().kind != Tok::String) throw SyntaxError{peek().pos, "a program is named by a path string"};
      decl.value = primary();
      expect(";");
      program.decls.push_back(std::move(decl));
      return;
    }
    if (token.text == "emit_limit") {
      take();
      decl.kind = DeclKind::EmitLimit;
      decl.value = expression();
      expect(";");
      program.decls.push_back(std::move(decl));
      return;
    }
    // A function
    Function function;
    function.pos = token.pos;
    const std::optional<ValueType> returnType = typeFromName(token.text);
    if (!returnType || *returnType == ValueType::Style) {
      if (reservedWords().contains(token.text)) throw SyntaxError{token.pos, "'" + token.text + "' is reserved"};
      throw SyntaxError{token.pos, "expected a declaration or a function, found " + describe(token)};
    }
    take();
    function.returnType = *returnType;
    function.name = identifier("a function name");
    expect("(");
    if (!isPunct(")")) {
      do {
        Param param;
        param.pos = peek().pos;
        param.type = valueType(false);
        param.name = identifier("a parameter name");
        function.params.push_back(std::move(param));
      } while (accept(","));
    }
    expect(")");
    function.body = block();
    program.functions.push_back(std::move(function));
  }

  ValueType valueType(bool allowStyle) {
    const Token &token = peek();
    const std::optional<ValueType> type = token.kind == Tok::Ident ? typeFromName(token.text) : std::nullopt;
    if (!type || *type == ValueType::Void || (*type == ValueType::Style && !allowStyle)) {
      if (token.kind == Tok::Ident && reservedWords().contains(token.text))
        throw SyntaxError{token.pos, "'" + token.text + "' is reserved"};
      throw SyntaxError{token.pos, "expected a type, found " + describe(token)};
    }
    take();
    return *type;
  }

  std::vector<StmtPtr> block() {
    expect("{");
    std::vector<StmtPtr> statements;
    while (!isPunct("}") && peek().kind != Tok::End) {
      try {
        statements.push_back(statement());
      } catch (const SyntaxError &error) {
        m_errors.push_back({error.pos, error.message});
        syncStatement();
      }
    }
    expect("}");
    return statements;
  }

  bool startsLocal() const {
    const Token &token = peek();
    if (token.kind != Tok::Ident) return false;
    const std::optional<ValueType> type = typeFromName(token.text);
    if (!type || *type == ValueType::Void) return false;
    // `float(x)` is a conversion call, not a declaration
    return peek(1).kind == Tok::Ident;
  }

  StmtPtr statement() {
    auto stmt = std::make_unique<Stmt>();
    stmt->pos = peek().pos;
    const Token &token = peek();
    if (isPunct("{")) {
      stmt->kind = StmtKind::Block;
      stmt->body = block();
      return stmt;
    }
    if (token.kind == Tok::Ident) {
      if (token.text == "if") return ifStatement();
      if (token.text == "for") return forStatement();
      if (token.text == "at" || token.text == "every" || token.text == "after" || token.text == "between") {
        if (isPunct("(", 1)) return timeline();
      }
      if (token.text == "break" || token.text == "continue") {
        stmt->kind = token.text == "break" ? StmtKind::Break : StmtKind::Continue;
        take();
        expect(";");
        return stmt;
      }
      if (token.text == "return") {
        take();
        stmt->kind = StmtKind::Return;
        if (!isPunct(";")) stmt->expr = expression();
        expect(";");
        return stmt;
      }
      if (reservedWords().contains(token.text)) throw SyntaxError{token.pos, "'" + token.text + "' is reserved"};
      if (startsLocal()) {
        stmt->kind = StmtKind::Local;
        stmt->type = valueType(false);
        stmt->name = identifier("a name");
        if (accept("=")) stmt->expr = expression();
        expect(";");
        return stmt;
      }
      // An assignment, a step or a call
      if (isPunct("(", 1)) {
        stmt->kind = StmtKind::ExprStmt;
        stmt->expr = expression();
        expect(";");
        return stmt;
      }
      stmt->name = identifier("a name");
      if (accept(".")) {
        const Token swizzle = take();
        if (swizzle.kind != Tok::Ident) throw SyntaxError{swizzle.pos, "expected a component after '.'"};
        stmt->swizzle = swizzle.text;
      }
      const Token op = take();
      if (op.kind == Tok::Punct && (op.text == "++" || op.text == "--")) {
        stmt->kind = StmtKind::Step;
        stmt->op = op.text;
        expect(";");
        return stmt;
      }
      if (op.kind == Tok::Punct && (op.text == "=" || op.text == "+=" || op.text == "-=" || op.text == "*=" || op.text == "/=")) {
        stmt->kind = StmtKind::Assign;
        stmt->op = op.text;
        stmt->expr = expression();
        if (isPunct("=")) throw SyntaxError{peek().pos, "an assignment is a statement, not an expression"};
        expect(";");
        return stmt;
      }
      throw SyntaxError{op.pos, "expected an assignment, found " + describe(op)};
    }
    throw SyntaxError{token.pos, "expected a statement, found " + describe(token)};
  }

  StmtPtr ifStatement() {
    auto stmt = std::make_unique<Stmt>();
    stmt->kind = StmtKind::If;
    stmt->pos = take().pos;
    expect("(");
    stmt->expr = expression();
    if (isPunct("=")) throw SyntaxError{peek().pos, "an assignment is not a condition: use '=='"};
    expect(")");
    if (!isPunct("{")) throw SyntaxError{peek().pos, "the body of an if needs braces"};
    stmt->body = block();
    if (isWord("else")) {
      take();
      if (isWord("if")) {
        stmt->elseBranch = ifStatement();
      } else {
        if (!isPunct("{")) throw SyntaxError{peek().pos, "the body of an else needs braces"};
        auto elseBlock = std::make_unique<Stmt>();
        elseBlock->kind = StmtKind::Block;
        elseBlock->pos = peek().pos;
        elseBlock->body = block();
        stmt->elseBranch = std::move(elseBlock);
      }
    }
    return stmt;
  }

  StmtPtr forStatement() {
    auto stmt = std::make_unique<Stmt>();
    stmt->kind = StmtKind::For;
    stmt->pos = take().pos;
    expect("(");
    if (!isWord("int")) throw SyntaxError{peek().pos, "a loop counter is an int: for (int i = 0; i < n; i++)"};
    take();
    stmt->name = identifier("the loop counter");
    expect("=");
    stmt->expr = expression();
    expect(";");
    const Token counter = take();
    if (counter.kind != Tok::Ident || counter.text != stmt->name)
      throw SyntaxError{counter.pos, "the loop condition compares the counter " + stmt->name};
    const Token compare = take();
    if (compare.kind != Tok::Punct || (compare.text != "<" && compare.text != "<=" && compare.text != ">" && compare.text != ">="))
      throw SyntaxError{compare.pos, "the loop condition is <, <=, > or >="};
    stmt->op = compare.text;
    stmt->expr2 = expression();
    expect(";");
    const Token stepCounter = take();
    if (stepCounter.kind != Tok::Ident || stepCounter.text != stmt->name)
      throw SyntaxError{stepCounter.pos, "the loop step changes the counter " + stmt->name};
    const Token step = take();
    if (step.kind == Tok::Punct && (step.text == "++" || step.text == "--")) {
      stmt->swizzle = step.text;
    } else if (step.kind == Tok::Punct && (step.text == "+=" || step.text == "-=")) {
      stmt->swizzle = step.text;
      stmt->expr3 = expression();
    } else {
      throw SyntaxError{step.pos, "the loop step is ++, --, += or -="};
    }
    expect(")");
    if (!isPunct("{")) throw SyntaxError{peek().pos, "the body of a for needs braces"};
    stmt->body = block();
    return stmt;
  }

  StmtPtr timeline() {
    auto stmt = std::make_unique<Stmt>();
    stmt->kind = StmtKind::Timeline;
    const Token word = take();
    stmt->pos = word.pos;
    stmt->name = word.text;
    expect("(");
    stmt->args.push_back(expression());
    while (accept(",")) stmt->args.push_back(expression());
    expect(")");
    if (!isPunct("{")) throw SyntaxError{peek().pos, "the body of " + word.text + " needs braces"};
    stmt->body = block();
    return stmt;
  }

  // Expressions, by precedence
  ExprPtr expression() { return ternary(); }

  ExprPtr makeBinary(std::string op, Pos pos, ExprPtr left, ExprPtr right) {
    auto expr = std::make_unique<Expr>();
    expr->kind = ExprKind::Binary;
    expr->pos = pos;
    expr->text = std::move(op);
    expr->args.push_back(std::move(left));
    expr->args.push_back(std::move(right));
    return expr;
  }

  ExprPtr ternary() {
    ExprPtr condition = binary(0);
    if (!isPunct("?")) return condition;
    const Pos pos = take().pos;
    ExprPtr whenTrue = expression();
    expect(":");
    ExprPtr whenFalse = expression();
    auto expr = std::make_unique<Expr>();
    expr->kind = ExprKind::Ternary;
    expr->pos = pos;
    expr->args.push_back(std::move(condition));
    expr->args.push_back(std::move(whenTrue));
    expr->args.push_back(std::move(whenFalse));
    return expr;
  }

  // Levels: || ; && ; == != ; < > <= >= ; + - ; * / %
  ExprPtr binary(int level) {
    static const std::vector<std::vector<std::string_view>> levels{
      {"||"}, {"&&"}, {"==", "!="}, {"<", ">", "<=", ">="}, {"+", "-"}, {"*", "/", "%"}};
    if (level == static_cast<int>(levels.size())) return unary();
    ExprPtr left = binary(level + 1);
    while (true) {
      const Token &token = peek();
      bool matched = false;
      if (token.kind == Tok::Punct) {
        for (const std::string_view op : levels[level]) {
          if (token.text == op) matched = true;
        }
      }
      if (!matched) return left;
      const Token op = take();
      ExprPtr right = binary(level + 1);
      left = makeBinary(op.text, op.pos, std::move(left), std::move(right));
    }
  }

  ExprPtr unary() {
    if (isPunct("-") || isPunct("!")) {
      const Token op = take();
      auto expr = std::make_unique<Expr>();
      expr->kind = ExprKind::Unary;
      expr->pos = op.pos;
      expr->text = op.text;
      expr->args.push_back(unary());
      return expr;
    }
    if (isPunct("++") || isPunct("--")) throw SyntaxError{peek().pos, "++ and -- are statements, not expressions"};
    return postfix();
  }

  ExprPtr postfix() {
    ExprPtr expr = primary();
    while (isPunct(".")) {
      const Pos pos = take().pos;
      const Token member = take();
      if (member.kind != Tok::Ident) throw SyntaxError{member.pos, "expected a component after '.'"};
      auto access = std::make_unique<Expr>();
      access->kind = ExprKind::Member;
      access->pos = pos;
      access->text = member.text;
      access->args.push_back(std::move(expr));
      expr = std::move(access);
    }
    if (isPunct("++") || isPunct("--")) throw SyntaxError{peek().pos, "++ and -- are statements, not expressions"};
    return expr;
  }

  ExprPtr primary() {
    const Token token = take();
    auto expr = std::make_unique<Expr>();
    expr->pos = token.pos;
    switch (token.kind) {
    case Tok::Int:
      expr->kind = ExprKind::Int;
      expr->intValue = token.intValue;
      return expr;
    case Tok::Float:
      expr->kind = ExprKind::Float;
      expr->floatValue = token.floatValue;
      return expr;
    case Tok::String:
      expr->kind = ExprKind::String;
      expr->text = token.text;
      return expr;
    case Tok::Ident:
      if (token.text == "true" || token.text == "false") {
        expr->kind = ExprKind::Bool;
        expr->boolValue = token.text == "true";
        return expr;
      }
      if (reservedWords().contains(token.text)) throw SyntaxError{token.pos, "'" + token.text + "' is reserved"};
      if (accept("(")) {
        expr->kind = ExprKind::Call;
        expr->text = token.text;
        if (!isPunct(")")) {
          do {
            expr->args.push_back(expression());
          } while (accept(","));
        }
        expect(")");
        return expr;
      }
      expr->kind = ExprKind::Ident;
      expr->text = token.text;
      return expr;
    case Tok::Punct:
      if (token.text == "(") {
        ExprPtr inner = expression();
        expect(")");
        return inner;
      }
      break;
    case Tok::End: break;
    }
    throw SyntaxError{token.pos, "expected an expression, found " + describe(token)};
  }

  std::vector<Token> m_tokens;
  std::vector<ParseError> &m_errors;
  size_t m_i = 0;
};
} // namespace

Program parse(const std::string_view source, std::vector<ParseError> &errors) {
  Lexer lexer(source, errors);
  std::vector<Token> tokens = lexer.run();
  Parser parser(std::move(tokens), errors);
  return parser.run();
}
} // namespace danmakufu::bullet::ast
