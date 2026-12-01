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

// TODO: Implement marking, sweeping, registered roots, suspension, and the
// collection policy.  Allocation and shadow-stack support are implemented above.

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
  // TODO
}

/// Unregister a previously registered environment
///
/// @param env  The environment to unregister
void gc_unregister_env(struct Env *env) {
  // TODO
}

/// Register a vector of AstNodes (forest) as a root
///
/// @param vec  The vector of AstNodes to register as a root
void gc_register_forest(struct AstNodeVec *vec) {
  // TODO
}

/// Unregister a previously registered AstNodeVec root
///
/// @param vec  The vector of AstNodes to unregister
void gc_unregister_forest(struct AstNodeVec *vec) {
  // TODO
}

/// Prevent collection from happening
void gc_suspend() {
  // TODO
}

/// Allow collection to happen again
void gc_resume() {
  // TODO
}

/// Run a full mark-sweep collection
void gc_collect() {
  // TODO
}
