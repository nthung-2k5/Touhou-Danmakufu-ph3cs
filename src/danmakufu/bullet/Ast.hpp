#pragma once

// The syntax tree of a bullet program (private to the library)

#include "danmakufu/bullet/Program.hpp"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace danmakufu::bullet::ast {
struct Pos {
  int line = 1;
  int column = 1;
};

struct Expr;
struct Stmt;
using ExprPtr = std::unique_ptr<Expr>;
using StmtPtr = std::unique_ptr<Stmt>;

enum class ExprKind : uint8_t { Int, Float, Bool, String, Ident, Call, Member, Unary, Binary, Ternary };

struct Expr {
  ExprKind kind{};
  Pos pos;
  int64_t intValue = 0;
  float floatValue = 0;
  bool boolValue = false;
  std::string text; // identifier, call name, string literal, swizzle, operator
  std::vector<ExprPtr> args; // call arguments; operands of unary (1), binary (2), ternary (3), member (1)
};

enum class StmtKind : uint8_t { Local, Assign, Step, If, For, Timeline, Break, Continue, Return, ExprStmt, Block };

struct Stmt {
  StmtKind kind{};
  Pos pos;
  ValueType type = ValueType::Void; // Local
  std::string name;                 // Local, Assign/Step target, For variable, Timeline kind
  std::string swizzle;              // Assign/Step target swizzle
  std::string op;                   // Assign operator ("=", "+=" ...), Step ("++"/"--"), For compare and step
  ExprPtr expr;                     // Local init, Assign value, If condition, Return value, ExprStmt call, For start
  ExprPtr expr2;                    // For bound
  ExprPtr expr3;                    // For step amount (+=/-=)
  std::vector<ExprPtr> args;        // Timeline counts
  std::vector<StmtPtr> body;        // Block, If then, For body, Timeline body
  StmtPtr elseBranch;               // If
};

struct Param {
  ValueType type{};
  std::string name;
  Pos pos;
};

struct Function {
  ValueType returnType = ValueType::Void;
  std::string name;
  std::vector<Param> params;
  std::vector<StmtPtr> body;
  Pos pos;
};

enum class DeclKind : uint8_t { Const, Uniform, State, ProgramRef, EmitLimit };

struct Decl {
  DeclKind kind{};
  Pos pos;
  ValueType type{};
  std::string name;
  bool group = false;
  ExprPtr value; // const value, uniform default, program path (String), emit limit
};

struct Program {
  ProgramKind kind = ProgramKind::Motion;
  std::vector<Decl> decls;
  std::vector<Function> functions;
};

struct ParseError {
  Pos pos;
  std::string message;
};

// Parses a whole file; collects syntax errors (it stops at the first error in a statement and resynchronises at the next `;` or
// `}`)
Program parse(std::string_view source, std::vector<ParseError> &errors);
} // namespace danmakufu::bullet::ast
