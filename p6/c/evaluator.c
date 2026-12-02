#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "evaluator.h"
#include "gc.h"
#include "lib_helpers.h"

char *EVAL_ERROR_MSG = NULL;

/// Convert a datum AstNode (identified by index in the arena) to a Value.  This
/// only works with BOOL, INT, DBL, CHAR, STR, SYMBOL, CONS, VEC, and EMPTY_CONS
/// types.
///
/// @param node The node to evaluate
///
/// @return The resulting Value
struct Value *ast_to_value(struct AstNode *node) {
  struct Value *res = NULL;
  struct Value **vals[] = {&res};
  struct GcRootFrame frame = {
      .vals = vals,
      .num_vals = 1,
      .varrs = NULL,
      .num_varrs = 0,
      .nodes = NULL,
      .num_nodes = 0,
      .envs = NULL,
      .num_envs = 0,
      .prev = NULL,
  };
  gc_push_roots(&frame);

  switch (node->type) {
  case BOOL_TRUE_DATUM: {
    res = alloc_value(TRUE_VAL);
    break;
  }
  case BOOL_FALSE_DATUM: {
    res = alloc_value(FALSE_VAL);
    break;
  }
  case INT_DATUM: {
    res = alloc_value(INT_VAL);
    res->data.int_val = node->data.int_node;
    break;
  }
  case DBL_DATUM: {
    res = alloc_value(DBL_VAL);
    res->data.dbl_val = node->data.dbl_node;
    break;
  }
  case CHAR_DATUM: {
    res = alloc_value(CHAR_VAL);
    res->data.char_val = node->data.char_node;
    break;
  }
  case STR_DATUM: {
    res = alloc_value(STR_VAL);
    res->data.str_val = strdup(node->data.str_node);
    break;
  }
  case SYMBOL_DATUM: {
    res = alloc_value(SYMBOL_VAL);
    res->data.symbol_name = strdup(node->data.symbol_node);
    break;
  }
  case EMPTY_CONS_DATUM: {
    res = alloc_value(EMPTY_VAL);
    break;
  }
  case CONS_DATUM: {
    res = alloc_value(CONS_VAL);
    res->data.cons.car = ast_to_value(node->data.cons_node.car);
    res->data.cons.cdr = ast_to_value(node->data.cons_node.cdr);
    break;
  }
  case VEC_DATUM: {
    res = alloc_value(VEC_VAL);
    res->data.vec.count = node->data.vec_node.count;
    res->data.vec.items = calloc(res->data.vec.count, sizeof(struct Value *));
    for (int i = 0; i < res->data.vec.count; ++i) {
      res->data.vec.items[i] = ast_to_value(node->data.vec_node.elements[i]);
    }
    break;
  }
  default: {
    EVAL_ERROR_MSG = strdup("Cannot convert this AST type to value");
    res = NULL;
    break;
  }
  }

  gc_pop_roots(&frame);
  return res;
}

/// Evaluate an AST node in the given environment, returning the resulting
/// runtime Value.
///
/// @param expr The node to evaluate
/// @param env  The current environment
///
/// @return The result of evaluation, or NULL if an error occurred (check
///         EVAL_ERROR_MSG)
struct Value *evaluate(struct AstNode *expr, struct Env *env) {
  struct Value *result = NULL;
  struct Value **vals[] = {&result};
  struct AstNode **nodes[] = {&expr};
  struct Env **envs[] = {&env};
  struct GcRootFrame frame = {
      .vals = vals,
      .num_vals = 1,
      .varrs = NULL,
      .num_varrs = 0,
      .nodes = nodes,
      .num_nodes = 1,
      .envs = envs,
      .num_envs = 1,
      .prev = NULL,
  };
  gc_push_roots(&frame);

  switch (expr->type) {
  case IDENTIFIER_NODE: {
    result = env_get(env, expr->data.identifier_node);
    break;
  }
  case DEFINE_VAR_NODE: {
    result = evaluate(expr->data.define_var_node.expr, env);
    if (result == NULL)
      break;
    const char *name = expr->data.define_var_node.id->data.identifier_node;
    env_put(env, name, result);
    break;
  }
  case SET_NODE: {
    result = evaluate(expr->data.set_node.expr, env);
    if (result == NULL)
      break;
    const char *name = expr->data.set_node.id->data.identifier_node;
    if (!env_update(env, name, result)) {
      EVAL_ERROR_MSG = strdup("Cannot set unbound variable");
      result = NULL;
    }
    break;
  }
  case BOOL_TRUE_DATUM:
  case BOOL_FALSE_DATUM:
  case INT_DATUM:
  case DBL_DATUM:
  case CHAR_DATUM:
  case STR_DATUM:
  case SYMBOL_DATUM:
  case EMPTY_CONS_DATUM:
  case CONS_DATUM:
  case VEC_DATUM: {
    result = ast_to_value(expr);
    break;
  }
  case IF_NODE: {
    struct Value *cond = NULL;
    struct Value **vals[] = {&cond};
    struct GcRootFrame if_frame = {
        .vals = vals,
        .num_vals = 1,
        .varrs = NULL,
        .num_varrs = 0,
        .nodes = NULL,
        .num_nodes = 0,
        .envs = NULL,
        .num_envs = 0,
        .prev = NULL,
    };
    gc_push_roots(&if_frame);
    cond = evaluate(expr->data.if_node.cond, env);
    if (cond == NULL) {
      gc_pop_roots(&if_frame);
      break;
    }
    if (cond->type != FALSE_VAL)
      result = evaluate(expr->data.if_node.if_true, env);
    else
      result = evaluate(expr->data.if_node.if_false, env);
    gc_pop_roots(&if_frame);
    break;
  }
  case AND_NODE: {
    struct AstNodeVec *exprs = &expr->data.and_node;
    if (exprs->count == 0) {
      result = alloc_value(TRUE_VAL);
      break;
    }
    for (int i = 0; i < exprs->count; ++i) {
      result = evaluate(exprs->elements[i], env);
      // NB: Short-circuit evaluation when false
      if (result == NULL || result->type == FALSE_VAL)
        break;
    }
    break;
  }
  case OR_NODE: {
    struct AstNodeVec *exprs = &expr->data.or_node;
    if (exprs->count == 0) {
      result = alloc_value(FALSE_VAL);
      break;
    }
    for (int i = 0; i < exprs->count; ++i) {
      result = evaluate(exprs->elements[i], env);
      // NB: Short-circuit evaluation when not false
      if (result == NULL || result->type != FALSE_VAL)
        break;
    }
    break;
  }
  case BEGIN_NODE: {
    struct AstNodeVec *exprs = &expr->data.begin_node;
    if (exprs->count == 0) {
      result = alloc_value(EMPTY_VAL);
      break;
    }
    for (int i = 0; i < exprs->count; ++i) {
      result = evaluate(exprs->elements[i], env);
      if (result == NULL)
        break;
    }
    break;
  }
  case CALL_NODE: {
    // Evaluation of a function call: (func arg1 arg2 ...)
    struct AstNodeVec *exprs = &expr->data.call_node;
    // Make sure the callee is valid
    struct Value *func = evaluate(exprs->elements[0], env);
    if (func == NULL)
      break;
    if (func->type != BUILT_IN_FUNC_VAL && func->type != LAMBDA_VAL) {
      EVAL_ERROR_MSG = strdup("Operator is not a procedure");
      break;
    }

    // Evaluate operands in a frame that protects the callee and argument array.
    int arg_count = exprs->count - 1;
    struct Value **args = calloc(arg_count, sizeof(struct Value *));
    struct AstNode *def = NULL;
    struct Env *inner = NULL;
    struct Value **vals[] = {&func, &result};
    struct AstNode **nodes[] = {&def};
    struct Env **envs[] = {&env, &inner};
    struct GcRootFrame call_frame = {
        .vals = vals,
        .num_vals = 2,
        .varrs = args,
        .num_varrs = arg_count,
        .nodes = nodes,
        .num_nodes = 1,
        .envs = envs,
        .num_envs = 2,
        .prev = NULL,
    };
    gc_push_roots(&call_frame);

    bool ok = true;
    for (int i = 0; i < arg_count; ++i) {
      args[i] = evaluate(exprs->elements[i + 1], env);
      if (args[i] == NULL) {
        ok = false;
        break;
      }
    }

    if (ok && func->type == BUILT_IN_FUNC_VAL) {
      // Evaluate a built-in function
      result = func->data.built_in.func(args, arg_count, env);
    } else if (ok) {
      // Bind arguments in a new environment and then recurse to interpret a
      // lambda body
      def = func->data.lambda.lambda_def;
      struct AstNodeVec *formals = &def->data.lambda_def_node.formals;
      if (arg_count != formals->count) {
        EVAL_ERROR_MSG = strdup("Wrong number of arguments to lambda");
      } else {
        inner = make_env(func->data.lambda.env);
        for (int i = 0; i < arg_count; ++i) {
          const char *pname = formals->elements[i]->data.identifier_node;
          env_put(inner, pname, args[i]);
        }

        struct AstNodeVec *body = &def->data.lambda_def_node.body;
        if (body->count == 0)
          result = alloc_value(EMPTY_VAL);
        for (int i = 0; i < body->count; ++i) {
          result = evaluate(body->elements[i], inner);
          if (result == NULL)
            break;
        }
      }
    }
    gc_pop_roots(&call_frame);
    free(args);
    break;
  }
  case DEFINE_FUNC_NODE: {
    // The AstNodes for the ids, including the function name
    struct AstNodeVec *ids = &expr->data.define_func_node.ids;
    // The AstNodes for the body of the function
    struct AstNodeVec *body = &expr->data.define_func_node.body;
    // The function name
    const char *name_str = ids->elements[0]->data.identifier_node;

    // We need to make a LAMBDA_DEF_NODE!
    struct AstNode *lambda_node = NULL;
    struct Env *captured = NULL;
    struct Value **func_vals[] = {&result};
    struct AstNode **func_nodes[] = {&lambda_node};
    struct Env **func_envs[] = {&captured};
    struct GcRootFrame func_frame = {
        .vals = func_vals,
        .num_vals = 1,
        .varrs = NULL,
        .num_varrs = 0,
        .nodes = func_nodes,
        .num_nodes = 1,
        .envs = func_envs,
        .num_envs = 1,
        .prev = NULL,
    };
    gc_push_roots(&func_frame);

    lambda_node = alloc_astnode(LAMBDA_DEF_NODE);
    int formal_count = ids->count - 1;
    // Copy the Ids (but not the name) to the lambda's formals
    lambda_node->data.lambda_def_node.formals.count = formal_count;
    lambda_node->data.lambda_def_node.formals.capacity = formal_count;
    lambda_node->data.lambda_def_node.formals.elements =
        malloc(formal_count * sizeof(struct AstNode));
    if (formal_count > 0) {
      memcpy(lambda_node->data.lambda_def_node.formals.elements,
             &ids->elements[1], formal_count * sizeof(struct AstNode *));
    }
    // Copy the body to the lambda's body
    lambda_node->data.lambda_def_node.body.count = body->count;
    lambda_node->data.lambda_def_node.body.capacity = body->count;
    lambda_node->data.lambda_def_node.body.elements =
        malloc(body->count * sizeof(struct AstNode *));
    if (body->count > 0) {
      memcpy(lambda_node->data.lambda_def_node.body.elements, body->elements,
             body->count * sizeof(struct AstNode *));
    }


    // Now make the lambda value and put it in the environment
    result = alloc_value(LAMBDA_VAL);
    captured = make_env(env);
    result->data.lambda.env = captured;
    result->data.lambda.lambda_def = lambda_node;
    env_put(env, name_str, result);
    gc_pop_roots(&func_frame);
    break;
  }
  case COND_NODE: {
    struct AstNodeVec *conditions = &expr->data.cond_node;
    bool matched = false;
    struct Value *test_val = NULL;
    struct Value **vals[] = {&test_val};
    struct GcRootFrame cond_frame = {
        .vals = vals,
        .num_vals = 1,
        .varrs = NULL,
        .num_varrs = 0,
        .nodes = NULL,
        .num_nodes = 0,
        .envs = NULL,
        .num_envs = 0,
        .prev = NULL,
    };
    gc_push_roots(&cond_frame);
    for (int i = 0; i < conditions->count && !matched; ++i) {
      struct AstNode *cond_obj = conditions->elements[i];
      test_val = evaluate(cond_obj->data.condition_obj.test, env);
      if (test_val == NULL)
        break;
      if (test_val->type != FALSE_VAL) {
        matched = true;
        struct AstNodeVec *exprs = &cond_obj->data.condition_obj.exprs;
        if (exprs->count == 0)
          result = alloc_value(EMPTY_VAL);
        for (int j = 0; j < exprs->count; ++j) {
          result = evaluate(exprs->elements[j], env);
          if (result == NULL)
            break;
        }
      }
    }
    gc_pop_roots(&cond_frame);
    if (!matched && EVAL_ERROR_MSG == NULL)
      EVAL_ERROR_MSG = strdup("All cond arms evaluated false");
    break;
  }
  case LET_NODE: {
    struct Env *inner = NULL;
    struct Value *v = NULL;
    struct Value **vals[] = {&v};
    struct Env **envs[] = {&inner};
    struct GcRootFrame let_frame = {
        .vals = vals,
        .num_vals = 1,
        .varrs = NULL,
        .num_varrs = 0,
        .nodes = NULL,
        .num_nodes = 0,
        .envs = envs,
        .num_envs = 1,
        .prev = NULL,
    };
    gc_push_roots(&let_frame);
    inner = make_env(env);
    bool ok = true;
    for (int i = 0; i < expr->data.let_node.vars.count; ++i) {
      struct AstNode *let_def = expr->data.let_node.vars.elements[i];
      v = evaluate(let_def->data.let_def_obj.val, env);
      if (v == NULL) {
        ok = false;
        break;
      }
      const char *name = let_def->data.let_def_obj.id->data.identifier_node;
      env_put(inner, name, v);
    }
    if (ok && expr->data.let_node.body.count == 0)
      result = alloc_value(EMPTY_VAL);
    for (int i = 0; ok && i < expr->data.let_node.body.count; ++i) {
      result = evaluate(expr->data.let_node.body.elements[i], inner);
      if (result == NULL)
        break;
    }
    gc_pop_roots(&let_frame);
    break;
  }
  case LAMBDA_DEF_NODE: {
    result = alloc_value(LAMBDA_VAL);
    result->data.lambda.env = make_env(env);
    result->data.lambda.lambda_def = expr;
    break;
  }
  case QUOTE_NODE:
    result = evaluate(expr->data.quote_node, env);
    break;
  case TICK_NODE:
    result = evaluate(expr->data.tick_node, env);
    break;
  default:
    EVAL_ERROR_MSG = strdup("Unknown AST node type");
    break;
  }
  gc_pop_roots(&frame);
  return result;
}

/// Allocate a new garbage collected Value
///
/// @param type The type of value to allocate
///
/// @return A pointer to the newly allocated Value
struct Value *alloc_value(ValueType type) {
  struct Value *v = gc_alloc(GC_OBJ_VALUE, sizeof(struct Value));
  v->type = type;
  return v;
}
