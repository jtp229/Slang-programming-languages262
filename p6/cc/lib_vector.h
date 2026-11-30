#pragma once

#include <memory>
#include <unordered_map>

#include "lib_helpers.h"

/// Populat e the provided `map` with a standard set of vector functions
///
/// @param map The map to populate with vector functions
void makeVectorFuncs(
    std::unordered_map<std::string, std::shared_ptr<Value>> &map) {
  using namespace std;
  auto len = std::make_shared<BuiltInFuncVal>(
      "vector-length",
      [=](vector<std::shared_ptr<Value>> &args)
          -> variant<std::shared_ptr<Value>, Error> {
        auto name = "vector-length";
        if (auto v = ensureArgCountEquals(args, 1, name); v.has_value())
          return v.value();
        if (auto v =
                ensureArgTypeIn(args, 0, name, {VEC_VAL},
                                "Run-time Error: Argument is not a vector");
            v.has_value())
          return v.value();
        return std::make_shared<IntVal>(
            std::static_pointer_cast<VecVal>(args[0])->items.size());
      });

  auto get = std::make_shared<BuiltInFuncVal>(
      "vector-get",
      [=](vector<std::shared_ptr<Value>> &args)
          -> variant<std::shared_ptr<Value>, Error> {
        auto name = "vector-get";
        if (auto v = ensureArgCountEquals(args, 2, name); v.has_value())
          return v.value();
        if (auto v =
                ensureArgTypeIn(args, 0, name, {VEC_VAL},
                                "Run-time Error: Argument is not a vector");
            v.has_value())
          return v.value();
        if (auto v =
                ensureArgTypeIn(args, 1, name, {INT_VAL},
                                "Run-time Error: Argument is not an integer");
            v.has_value())
          return v.value();
        auto vec = std::static_pointer_cast<VecVal>(args[0]);
        auto idx = std::static_pointer_cast<IntVal>(args[1])->val;
        if (idx < 0 || idx >= (int)vec->items.size())
          return Error("Vector index out of bounds");
        return vec->items[idx];
      });

  auto set = std::make_shared<BuiltInFuncVal>(
      "vector-set!",
      [=](vector<std::shared_ptr<Value>> &args)
          -> variant<std::shared_ptr<Value>, Error> {
        auto name = "vector-set!";
        if (auto v = ensureArgCountEquals(args, 3, name); v.has_value())
          return v.value();
        if (auto v =
                ensureArgTypeIn(args, 0, name, {VEC_VAL},
                                "Run-time Error: Argument is not a vector");
            v.has_value())
          return v.value();
        if (auto v =
                ensureArgTypeIn(args, 1, name, {INT_VAL},
                                "Run-time Error: Argument is not an integer");
            v.has_value())
          return v.value();
        auto vec = std::static_pointer_cast<VecVal>(args[0]);
        auto idx = std::static_pointer_cast<IntVal>(args[1])->val;
        if (idx < 0 || idx >= (int)vec->items.size())
          return Error("Vector index out of bounds");
        vec->items[idx] = args[2];
        return args[2];
      });

  auto makeVec =
      std::make_shared<BuiltInFuncVal>(
          "vector",
          [=](vector<std::shared_ptr<Value>> &args)
              -> variant<std::shared_ptr<Value>, Error> {
            return std::make_shared<VecVal>(std::move(args));
          });

  auto isVec = std::make_shared<BuiltInFuncVal>(
      "vector?",
      [=](vector<std::shared_ptr<Value>> &args)
          -> variant<std::shared_ptr<Value>, Error> {
        auto name = "vector?";
        if (auto v = ensureArgCountEquals(args, 1, name); v.has_value())
          return v.value();
        return (args[0]->type == VEC_VAL)
                   ? static_cast<std::shared_ptr<Value>>(std::make_shared<BoolTrueVal>())
                   : static_cast<std::shared_ptr<Value>>(std::make_shared<BoolFalseVal>());
      });

  for (auto f : {len, get, set, makeVec, isVec})
    map.insert({f->name, f});
}