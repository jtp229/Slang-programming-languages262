#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast_nodes.h"
#include "env.h"
#include "gc.h"
#include "values.h"

// GC-managed objects form an intrusive list.  Each allocation has a header
// immediately before the returned object payload.
static struct GcHeader *gc_all_objects = NULL;

// The shadow stack contains frames living on interpreter call stacks.
static struct GcRootFrame *gc_root_stack = NULL;

// Long-lived interpreter roots.
static struct Env *gc_registered_env = NULL;
static struct AstNodeVec *gc_registered_forest = NULL;

// Collection control and adaptive collection policy.
static int gc_suspend_count = 0;
static int gc_allocations_since_collection = 0;
static int gc_collection_threshold = 1024;

// TODO: Implement marking, sweeping, registered roots, suspension, and the
// collection policy.  Allocation and shadow-stack support are implemented above.
static void mark_shadow_roots(void);
static void mark_env(struct Env *env);
static void mark_ast_vec(struct AstNodeVec *vec);

static void free_ast_node(struct AstNode *node);
static void free_value(struct Value *value);
static void free_env(struct Env *env);

/// Push a frame onto the shadow stack
///
/// @param frame The GC root frame to push onto the shadow stack
void gc_push_roots(struct GcRootFrame *frame) {
  frame->prev = gc_root_stack;
  gc_root_stack = frame;
}

/// Pop the most recently pushed frame from the shadow stack
///
/// @param frame The GC root frame to pop from the shadow stack
void gc_pop_roots(struct GcRootFrame *frame) {
  // The frame must be the current top of the stack.
  if (gc_root_stack != frame)
    abort();
  gc_root_stack = frame->prev;
  frame->prev = NULL;
}

/// Allocate a GC-managed block of `size` bytes for an object of the given
/// kind.  Returns a pointer to the usable object body, with all bytes set to
/// zero.  May trigger a collection before allocating.
///
/// @param kind The kind of object (Value, AstNode, or Env)
/// @param size The size of the object
///
/// @return a pointer to the payload of the allocated, gc-managed object
void *gc_alloc(GcObjKind kind, size_t size) {
  ++gc_allocations_since_collection;
  if (gc_suspend_count == 0 &&
      gc_allocations_since_collection >= gc_collection_threshold)
    gc_collect();

  struct GcHeader *header = calloc(1, sizeof(struct GcHeader) + size);
  if (!header)
    abort();

  header->next = gc_all_objects;
  header->kind = kind;
  header->marked = false;
  gc_all_objects = header;

  return (void *)(header + 1);
}

/// Register the global environment as a root
///
/// @param env  The environment to register as a root
void gc_register_env(struct Env *env) {
  gc_registered_env = env;
}

/// Unregister a previously registered environment
///
/// @param env  The environment to unregister
void gc_unregister_env(struct Env *env) {
  if (gc_registered_env == env)
    gc_registered_env = NULL;
}

/// Register a vector of AstNodes (forest) as a root
///
/// @param vec  The vector of AstNodes to register as a root
void gc_register_forest(struct AstNodeVec *vec) {
  gc_registered_forest = vec;
}

/// Unregister a previously registered AstNodeVec root
///
/// @param vec  The vector of AstNodes to unregister
void gc_unregister_forest(struct AstNodeVec *vec) {
  if (gc_registered_forest == vec)
    gc_registered_forest = NULL;
}

/// Prevent collection from happening
void gc_suspend() {
  ++gc_suspend_count;
}

/// Allow collection to happen again
void gc_resume() {
  if (gc_suspend_count > 0)
    --gc_suspend_count;
}

/// Run a full mark-sweep collection
void gc_collect() {
  mark_shadow_roots();
  if (gc_registered_env)
    mark_env(gc_registered_env);
  if (gc_registered_forest)
    mark_ast_vec(gc_registered_forest);

  int survivors = 0;
  struct GcHeader **link = &gc_all_objects;
  while (*link) {
    struct GcHeader *header = *link;
    if (header->marked) {
      header->marked = false;
      ++survivors;
      link = &header->next;
      continue;
    }

    void *payload = (void *)(header + 1);
    switch (header->kind) {
    case GC_OBJ_VALUE:
      free_value((struct Value *)payload);
      break;
    case GC_OBJ_ASTNODE:
      free_ast_node((struct AstNode *)payload);
      break;
    case GC_OBJ_ENV:
      free_env((struct Env *)payload);
      break;
    }

    *link = header->next;
    free(header);
  }

  gc_allocations_since_collection = 0;
  gc_collection_threshold = survivors * 2;
  if (gc_collection_threshold < 1024)
    gc_collection_threshold = 1024;
}

// TODO: Implement registered roots, suspension, and the collection policy.
// Marking and sweeping are implemented below.

static struct GcHeader *gc_header(void *payload) {
  return ((struct GcHeader *)payload) - 1;
}

static void mark_ast(struct AstNode *node);
static void mark_env(struct Env *env);

static void mark_ast_vec(struct AstNodeVec *vec) {
  if (!vec || !vec->elements)
    return;
  for (int i = 0; i < vec->count; ++i)
    mark_ast(vec->elements[i]);
}

static void mark_ast(struct AstNode *node) {
  if (!node)
    return;
  struct GcHeader *header = gc_header(node);
  if (header->marked)
    return;
  header->marked = true;

  switch (node->type) {
  case CONS_DATUM:
    mark_ast(node->data.cons_node.car);
    mark_ast(node->data.cons_node.cdr);
    break;
  case VEC_DATUM:
    mark_ast_vec(&node->data.vec_node);
    break;
  case AND_NODE:
    mark_ast_vec(&node->data.and_node);
    break;
  case BEGIN_NODE:
    mark_ast_vec(&node->data.begin_node);
    break;
  case CALL_NODE:
    mark_ast_vec(&node->data.call_node);
    break;
  case OR_NODE:
    mark_ast_vec(&node->data.or_node);
    break;
  case COND_NODE:
    mark_ast_vec(&node->data.cond_node);
    break;
  case DEFINE_VAR_NODE:
    mark_ast(node->data.define_var_node.id);
    mark_ast(node->data.define_var_node.expr);
    break;
  case DEFINE_FUNC_NODE:
    mark_ast_vec(&node->data.define_func_node.ids);
    mark_ast_vec(&node->data.define_func_node.body);
    break;
  case IF_NODE:
    mark_ast(node->data.if_node.cond);
    mark_ast(node->data.if_node.if_true);
    mark_ast(node->data.if_node.if_false);
    break;
  case LAMBDA_DEF_NODE:
    mark_ast_vec(&node->data.lambda_def_node.formals);
    mark_ast_vec(&node->data.lambda_def_node.body);
    break;
  case QUOTE_NODE:
    mark_ast(node->data.quote_node);
    break;
  case SET_NODE:
    mark_ast(node->data.set_node.id);
    mark_ast(node->data.set_node.expr);
    break;
  case TICK_NODE:
    mark_ast(node->data.tick_node);
    break;
  case LET_NODE:
    mark_ast_vec(&node->data.let_node.vars);
    mark_ast_vec(&node->data.let_node.body);
    break;
  case CONDITION_OBJ:
    mark_ast(node->data.condition_obj.test);
    mark_ast_vec(&node->data.condition_obj.exprs);
    break;
  case LET_DEF_OBJ:
    mark_ast(node->data.let_def_obj.id);
    mark_ast(node->data.let_def_obj.val);
    break;
  default:
    break;
  }
}

static void mark_value(struct Value *value) {
  if (!value)
    return;
  struct GcHeader *header = gc_header(value);
  if (header->marked)
    return;
  header->marked = true;

  switch (value->type) {
  case VEC_VAL:
    for (int i = 0; i < value->data.vec.count; ++i)
      mark_value(value->data.vec.items[i]);
    break;
  case CONS_VAL:
    mark_value(value->data.cons.car);
    mark_value(value->data.cons.cdr);
    break;
  case LAMBDA_VAL:
    mark_env(value->data.lambda.env);
    mark_ast(value->data.lambda.lambda_def);
    break;
  default:
    break;
  }
}

static void mark_env(struct Env *env) {
  if (!env)
    return;
  struct GcHeader *header = gc_header(env);
  if (header->marked)
    return;
  header->marked = true;

  mark_env(env->outer);
  for (int i = 0; i < ENV_BUCKETS; ++i) {
    for (struct EnvEntry *entry = env->buckets[i]; entry;
         entry = entry->next)
      mark_value(entry->val);
  }
}

static void mark_shadow_roots(void) {
  for (struct GcRootFrame *frame = gc_root_stack; frame; frame = frame->prev) {
    if (frame->vals) {
      for (int i = 0; i < frame->num_vals; ++i)
        mark_value(*frame->vals[i]);
    }
    if (frame->varrs) {
      for (int i = 0; i < frame->num_varrs; ++i)
        mark_value(frame->varrs[i]);
    }
    if (frame->nodes) {
      for (int i = 0; i < frame->num_nodes; ++i)
        mark_ast(*frame->nodes[i]);
    }
    if (frame->envs) {
      for (int i = 0; i < frame->num_envs; ++i)
        mark_env(*frame->envs[i]);
    }
  }
}

static void free_ast_node(struct AstNode *node) {
  if (!node)
    return;

  switch (node->type) {
  case STR_DATUM:
    free(node->data.str_node);
    break;
  case SYMBOL_DATUM:
    free(node->data.symbol_node);
    break;
  case IDENTIFIER_NODE:
    free(node->data.identifier_node);
    break;
  case VEC_DATUM:
    free(node->data.vec_node.elements);
    break;
  case AND_NODE:
    free(node->data.and_node.elements);
    break;
  case BEGIN_NODE:
    free(node->data.begin_node.elements);
    break;
  case CALL_NODE:
    free(node->data.call_node.elements);
    break;
  case OR_NODE:
    free(node->data.or_node.elements);
    break;
  case COND_NODE:
    free(node->data.cond_node.elements);
    break;
  case DEFINE_FUNC_NODE:
    free(node->data.define_func_node.ids.elements);
    free(node->data.define_func_node.body.elements);
    break;
  case LAMBDA_DEF_NODE:
    free(node->data.lambda_def_node.formals.elements);
    free(node->data.lambda_def_node.body.elements);
    break;
  case LET_NODE:
    free(node->data.let_node.vars.elements);
    free(node->data.let_node.body.elements);
    break;
  case CONDITION_OBJ:
    free(node->data.condition_obj.exprs.elements);
    break;
  default:
    break;
  }
}

static void free_value(struct Value *value) {
  if (!value)
    return;

  switch (value->type) {
  case STR_VAL:
    free(value->data.str_val);
    break;
  case SYMBOL_VAL:
    free(value->data.symbol_name);
    break;
  case VEC_VAL:
    free(value->data.vec.items);
    break;
  case BUILT_IN_FUNC_VAL:
    free(value->data.built_in.name);
    break;
  default:
    break;
  }
}

static void free_env(struct Env *env) {
  if (!env)
    return;

  for (int i = 0; i < ENV_BUCKETS; ++i) {
    struct EnvEntry *entry = env->buckets[i];
    while (entry) {
      struct EnvEntry *next = entry->next;
      free(entry->key);
      free(entry);
      entry = next;
    }
  }
}
