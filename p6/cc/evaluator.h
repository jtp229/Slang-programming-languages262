#pragma once

#include <memory>
#include <string>
#include <vector>

#include "ast_nodes.h"
#include "env.h"

/// Interpret an AstNode in an environment to produce a value
///
/// @param expr The root Abstract Syntax Tree (AST) node to evaluate
/// @param env  The environment in which to evaluate `expr`
///
/// @return A variant containing either the successfully evaluated Value or an
///         Error
std::variant<std::shared_ptr<Value>, Error>
evaluate(std::shared_ptr<AstNode> expr, std::shared_ptr<Env> env) {
  using namespace std;

  if (expr->type == IDENTIFIER_NODE) {
    auto n = std::static_pointer_cast<IdentifierNode>(expr);
    return env->get(n->id);
  } else if (expr->type == DEFINE_VAR_NODE) {
    auto n = std::static_pointer_cast<DefineVarNode>(expr);
    auto val = evaluate(n->expr, env);
    if (holds_alternative<Error>(val))
      return val;
    env->put(n->id->id, get<std::shared_ptr<Value>>(val));
    return val;
  } else if (expr->type == SET_NODE) {
    auto n = std::static_pointer_cast<SetNode>(expr);
    auto val = evaluate(n->expr, env);
    if (holds_alternative<Error>(val))
      return val;
    if (!env->update(n->id->id, get<std::shared_ptr<Value>>(val)))
      return Error("Cannot set unbound variable");
    return val;
  } else if (expr->type == BOOL_FALSE_NODE) {
    return std::make_shared<BoolFalseVal>();
  } else if (expr->type == BOOL_TRUE_NODE) {
    return std::make_shared<BoolTrueVal>();
  } else if (expr->type == INT_NODE) {
    return std::make_shared<IntVal>(std::static_pointer_cast<IntNode>(expr)->val);
  } else if (expr->type == DBL_NODE) {
    return std::make_shared<DblVal>(std::static_pointer_cast<DblNode>(expr)->val);
  } else if (expr->type == IF_NODE) {
    auto n = std::static_pointer_cast<IfNode>(expr);
    auto arm = evaluate(n->cond, env);
    if (holds_alternative<Error>(arm))
      return arm;
    if (get<std::shared_ptr<Value>>(arm)->type == FALSE_VAL)
      return evaluate(n->if_false, env);
    return evaluate(n->if_true, env);
  } else if (expr->type == AND_NODE) {
    auto n = std::static_pointer_cast<AndNode>(expr);
    for (size_t i = 0; i + 1 < n->exprs.size(); ++i) {
      auto res = evaluate(n->exprs[i], env);
      if (holds_alternative<Error>(res) ||
          get<std::shared_ptr<Value>>(res)->type == FALSE_VAL)
        return res;
    }
    return evaluate(n->exprs.back(), env);
  } else if (expr->type == OR_NODE) {
    auto n = std::static_pointer_cast<OrNode>(expr);
    for (size_t i = 0; i + 1 < n->exprs.size(); ++i) {
      auto res = evaluate(n->exprs[i], env);
      if (holds_alternative<Error>(res) ||
          get<std::shared_ptr<Value>>(res)->type != FALSE_VAL)
        return res;
    }
    return evaluate(n->exprs.back(), env);
  } else if (expr->type == BEGIN_NODE) {
    auto n = std::static_pointer_cast<BeginNode>(expr);
    for (size_t i = 0; i + 1 < n->exprs.size(); ++i) {
      auto res = evaluate(n->exprs[i], env);
      if (holds_alternative<Error>(res))
        return res;
    }
    return evaluate(n->exprs.back(), env);
  } else if (expr->type == CHAR_NODE) {
    return std::make_shared<CharVal>(std::static_pointer_cast<CharNode>(expr)->val);
  } else if (expr->type == CONS_NODE) {
    auto n = std::static_pointer_cast<ConsNode>(expr);
    auto car = evaluate(n->car, env);
    if (holds_alternative<Error>(car))
      return car;
    auto cdr = evaluate(n->cdr, env);
    if (holds_alternative<Error>(cdr))
      return cdr;
    return ConsVal::makeCons(get<std::shared_ptr<Value>>(car),
                             get<std::shared_ptr<Value>>(cdr));
  } else if (expr->type == EMPTY_CONS_NODE) {
    return std::make_shared<EmptyConsVal>();
  } else if (expr->type == STR_NODE) {
    return std::make_shared<StrVal>(std::static_pointer_cast<StrNode>(expr)->val);
  } else if (expr->type == SYMBOL_NODE) {
    return std::make_shared<SymbolVal>(std::static_pointer_cast<SymbolNode>(expr)->name);
  } else if (expr->type == VEC_NODE) {
    auto n = std::static_pointer_cast<VecNode>(expr);
    vector<std::shared_ptr<Value>> items;
    for (auto &i : n->items) {
      auto item = evaluate(i, env);
      if (holds_alternative<Error>(item))
        return item;
      items.push_back(get<std::shared_ptr<Value>>(item));
    }
    return std::make_shared<VecVal>(std::move(items));
  } else if (expr->type == CALL_NODE) {
    auto n = std::static_pointer_cast<CallNode>(expr);

    auto ff = evaluate(n->exprs[0], env);
    if (holds_alternative<Error>(ff))
      return ff;
    auto func = get<std::shared_ptr<Value>>(ff);
    if (func->type != BUILT_IN_FUNC_VAL && func->type != LAMBDA_VAL)
      return Error("Operator is not a procedure");

    vector<std::shared_ptr<Value>> args;
    for (unsigned i = 1; i < n->exprs.size(); ++i) {
      auto v = evaluate(n->exprs[i], env);
      if (holds_alternative<Error>(v))
        return v;
      args.push_back(get<std::shared_ptr<Value>>(v));
    }

    if (func->type == BUILT_IN_FUNC_VAL)
      return std::static_pointer_cast<BuiltInFuncVal>(func)->func(args);

    // Lambdas require us to put the args into the lambda scope
    auto lambda = std::static_pointer_cast<LambdaVal>(func);
    if (args.size() != lambda->lambdaDef->formals.size())
      return Error("Wrong number of arguments to lambda: expect " +
                   to_string(lambda->lambdaDef->formals.size()));

    auto inner_env = Env::makeInner(lambda->env);
    for (unsigned i = 0; i < args.size(); ++i)
      inner_env->put(lambda->lambdaDef->formals[i]->id, args[i]);

    // Evaluate the lambda body, and return the value of the last expression
    for (size_t i = 0; i + 1 < lambda->lambdaDef->body.size(); ++i) {
      auto res = evaluate(lambda->lambdaDef->body[i], inner_env);
      if (holds_alternative<Error>(res))
        return res;
    }
    return evaluate(lambda->lambdaDef->body.back(), inner_env);
  } else if (expr->type == COND_NODE) {
    auto n = std::static_pointer_cast<CondNode>(expr);
    for (auto cond : n->conditions) {
      auto res = evaluate(cond.test, env);
      if (holds_alternative<Error>(res))
        return res;

      if (get<std::shared_ptr<Value>>(res)->type != FALSE_VAL) {
        for (size_t i = 0; i + 1 < cond.exprs.size(); ++i) {
          auto r = evaluate(cond.exprs[i], env);
          if (holds_alternative<Error>(r))
            return r;
        }
        return evaluate(cond.exprs.back(), env);
      }
    }
    return Error("All cond arms evaluated false");
  } else if (expr->type == DEFINE_FUNC_NODE) {
    auto n = std::static_pointer_cast<DefineFuncNode>(expr);
    std::vector<std::shared_ptr<IdentifierNode>> args(n->ids.begin() + 1,
                                                       n->ids.end());
    auto name = n->ids[0];
    auto body = n->body;
    auto def = std::make_shared<LambdaDefNode>(std::move(args), std::move(body));
    auto func = std::make_shared<LambdaVal>(env, def);
    env->put(name->id, func);
    return func;
  } else if (expr->type == LAMBDA_DEF_NODE) {
    auto n = std::static_pointer_cast<LambdaDefNode>(expr);
    return std::make_shared<LambdaVal>(Env::makeInner(env), n);
  } else if (expr->type == QUOTE_NODE) {
    return evaluate(std::static_pointer_cast<QuoteNode>(expr)->datum, env);
  } else if (expr->type == TICK_NODE) {
    return evaluate(std::static_pointer_cast<TickNode>(expr)->datum, env);
  } else if (expr->type == LET_NODE) {
    auto n = std::static_pointer_cast<LetNode>(expr);
    auto inner = Env::makeInner(env);
    for (auto &b : n->vars) {
      auto d = evaluate(b.val, env);
      if (holds_alternative<Error>(d))
        return d;
      inner->put(b.id->id, get<std::shared_ptr<Value>>(d));
    }
    for (size_t i = 0; i + 1 < n->body.size(); ++i) {
      auto res = evaluate(n->body[i], inner);
      if (holds_alternative<Error>(res))
        return res;
    }
    return evaluate(n->body.back(), inner);
  }
  terminate(); // This should be unreachable!
}
