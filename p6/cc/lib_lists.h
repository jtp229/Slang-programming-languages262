#pragma once

#include <memory>
#include <unordered_map>

#include "lib_helpers.h"

/// Populate the provided `map` with a standard set of list functions
///
/// @param map The map to populate with list functions
void makeListFuncs(std::unordered_map<std::string, std::shared_ptr<Value>> &map) {
  using namespace std;
  auto car = unary(
      "car",
      [=](std::shared_ptr<Value> cons)
          -> variant<std::shared_ptr<Value>, Error> {
        if (cons->type == EMPTY_VAL)
          return Error("Pair expected");
        return std::static_pointer_cast<ConsVal>(cons)->car;
      },
      CONS_VAL, EMPTY_VAL, "Run-time Error: Argument is not a cons cell");

  auto cdr = unary(
      "cdr",
      [=](std::shared_ptr<Value> cons)
          -> variant<std::shared_ptr<Value>, Error> {
        if (cons->type == EMPTY_VAL)
          return Error("Pair expected");
        return std::static_pointer_cast<ConsVal>(cons)->cdr;
      },
      CONS_VAL, EMPTY_VAL, "Run-time Error: Argument is not a cons cell");

  auto cons = uncheckedBinary(
      "cons",
      [=](std::shared_ptr<Value> a1,
          std::shared_ptr<Value> a2)
          -> variant<std::shared_ptr<Value>, Error> {
        return ConsVal::makeCons(a1, a2);
      });

  auto list = std::make_shared<BuiltInFuncVal>(
      "list",
      [=](vector<std::shared_ptr<Value>> &args)
          -> variant<std::shared_ptr<Value>, Error> {
        return (args.size() == 0)
                   ? static_cast<std::shared_ptr<Value>>(std::make_shared<EmptyConsVal>())
                   : ConsVal::makeConsList(args);
      });

  auto isList = std::make_shared<BuiltInFuncVal>(
      "list?",
      [=](vector<std::shared_ptr<Value>> &args)
          -> variant<std::shared_ptr<Value>, Error> {
        if (auto v = ensureArgCountEquals(args, 1, "list?"); v.has_value())
          return v.value();
        auto arg = args[0];
        // NB: '() is a list
        if (arg->type == EMPTY_VAL)
          return static_cast<std::shared_ptr<Value>>(std::make_shared<BoolTrueVal>());
        if (arg->type != CONS_VAL)
          return static_cast<std::shared_ptr<Value>>(std::make_shared<BoolFalseVal>());
        auto cons = std::static_pointer_cast<ConsVal>(arg);
        if (cons->cdr->type == EMPTY_VAL || cons->cdr->type == CONS_VAL)
          return static_cast<std::shared_ptr<Value>>(std::make_shared<BoolTrueVal>());
        return static_cast<std::shared_ptr<Value>>(std::make_shared<BoolFalseVal>());
      });

  auto setCar = std::make_shared<BuiltInFuncVal>(
      "set-car!",
      [=](vector<std::shared_ptr<Value>> &args)
          -> variant<std::shared_ptr<Value>, Error> {
        if (auto v = ensureArgCountEquals(args, 2, "set-car!"); v.has_value())
          return v.value();
        auto arg1 = args[0];
        if (arg1->type == CONS_VAL) {
          std::static_pointer_cast<ConsVal>(arg1)->car = args[1];
          return args[1];
        } else if (arg1->type == EMPTY_VAL) {
          return Error("Cannot call set-car! on an empty cons cell");
        } else {
          return Error("Run-time Error: Argument is not a cons cell");
        }
      });

  auto setCdr = std::make_shared<BuiltInFuncVal>(
      "set-cdr!",
      [=](vector<std::shared_ptr<Value>> &args)
          -> variant<std::shared_ptr<Value>, Error> {
        if (auto v = ensureArgCountEquals(args, 2, "set-cdr!"); v.has_value())
          return v.value();
        auto arg1 = args[0];
        if (arg1->type == CONS_VAL) {
          std::static_pointer_cast<ConsVal>(arg1)->cdr = args[1];
          return args[1];
        } else if (arg1->type == EMPTY_VAL) {
          return Error("Cannot call set-cdr! on an empty cons cell");
        } else {
          return Error("Run-time Error: Argument is not a cons cell");
        }
      });

  auto isNull = std::make_shared<BuiltInFuncVal>(
      "null?",
      [=](vector<std::shared_ptr<Value>> &args)
          -> variant<std::shared_ptr<Value>, Error> {
        if (auto v = ensureArgCountEquals(args, 1, "null?"); v.has_value())
          return v.value();
        return (args[0]->type == EMPTY_VAL)
                   ? static_cast<std::shared_ptr<Value>>(std::make_shared<BoolTrueVal>())
                   : static_cast<std::shared_ptr<Value>>(std::make_shared<BoolFalseVal>());
      });

  for (auto f : {car, cdr, cons, list, isList, isNull, setCar, setCdr})
    map.insert({f->name, f});
}