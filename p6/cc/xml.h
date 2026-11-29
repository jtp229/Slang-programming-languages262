#pragma once

#include <memory>
#include <string>
#include <vector>

#include <tinyxml2.h>

#include "ast_nodes.h"
#include "util.h"

const char *TAG_ACTIONS = "Actions";
const char *TAG_AND = "And";
const char *TAG_BEGIN = "Begin";
const char *TAG_BINDING = "Binding";
const char *TAG_BINDINGS = "Bindings";
const char *TAG_BOOL = "Bool";
const char *TAG_CALL = "Call";
const char *TAG_CHAR = "Char";
const char *TAG_COND = "Cond";
const char *TAG_CONDITION = "Condition";
const char *TAG_CONS = "Cons";
const char *TAG_DBL = "Dbl";
const char *TAG_DEFINE_FUNC = "DefineFunc";
const char *TAG_DEFINE_VAR = "DefineVar";
const char *TAG_EMPTY = "Empty";
const char *TAG_EXPRESSIONS = "Expressions";
const char *TAG_FORMALS = "Formals";
const char *TAG_IDENTIFIER = "Identifier";
const char *TAG_IDENTIFIERS = "Identifiers";
const char *TAG_IF = "If";
const char *TAG_INT = "Int";
const char *TAG_LAMBDA = "Lambda";
const char *TAG_LET = "Let";
const char *TAG_OR = "Or";
const char *TAG_QUOTE = "Quote";
const char *TAG_SET = "Set";
const char *TAG_STR = "Str";
const char *TAG_SYMBOL = "Symbol";
const char *TAG_TEST = "Test";
const char *TAG_TICK = "Tick";
const char *TAG_VECTOR = "Vector";

/**
 * Transform an XML node into an ASTNode
 *
 * `node` -- A node from the xml parser.  Note that there isn't much type
 * information here to help us, and we don't have an XML schema, so we're going
 * to have to do some manual error checking.
 */
std::shared_ptr<AstNode> xmlToNode(tinyxml2::XMLElement *node) {
  std::string name = node->Name();
  // TODO: This doesn't do much error checking...
  if (name == TAG_IDENTIFIER) {
    auto val = unescape(node->Attribute("val"));
    return std::make_shared<IdentifierNode>(val);
  }
  if (name == TAG_BOOL) {
    if (node->Attribute("val") == std::string("false"))
      return std::make_shared<BoolFalseNode>();
    return std::make_shared<BoolTrueNode>();
  }
  if (name == TAG_INT) {
    return std::make_shared<IntNode>(std::stoi(node->Attribute("val")));
  }
  if (name == TAG_DBL) {
    return std::make_shared<DblNode>(std::stod(node->Attribute("val")));
  }
  if (name == TAG_CHAR) {
    return std::make_shared<CharNode>(unescape(node->Attribute("val"))[0]);
  }
  if (name == TAG_STR) {
    return std::make_shared<StrNode>(unescape(node->Attribute("val")));
  }
  if (name == TAG_SYMBOL) {
    auto val = unescape(node->Attribute("val"));
    return std::make_shared<SymbolNode>(val);
  }
  if (name == TAG_DEFINE_VAR) {
    auto c = node->FirstChildElement();
    auto id = std::static_pointer_cast<IdentifierNode>(xmlToNode(c));
    auto expr = xmlToNode(c->NextSiblingElement());
    return std::make_shared<DefineVarNode>(id, expr);
  }
  if (name == TAG_IF) {
    auto c = node->FirstChildElement();
    auto cond = xmlToNode(c);
    c = c->NextSiblingElement();
    auto ifTrue = xmlToNode(c);
    auto ifFalse = xmlToNode(c->NextSiblingElement());
    return std::make_shared<IfNode>(cond, ifTrue, ifFalse);
  }
  if (name == TAG_SET) {
    auto c = node->FirstChildElement();
    auto id = std::static_pointer_cast<IdentifierNode>(xmlToNode(c));
    auto expr = xmlToNode(c->NextSiblingElement());
    return std::make_shared<SetNode>(id, expr);
  }
  if (name == TAG_QUOTE) {
    auto datum = std::static_pointer_cast<Datum>(xmlToNode(node->FirstChildElement()));
    return std::make_shared<QuoteNode>(datum);
  }
  if (name == TAG_TICK) {
    auto datum = std::static_pointer_cast<Datum>(xmlToNode(node->FirstChildElement()));
    return std::make_shared<TickNode>(datum);
  }
  if (name == TAG_AND) {
    std::vector<std::shared_ptr<AstNode>> exprs;
    for (auto c = node->FirstChildElement(); c; c = c->NextSiblingElement()) {
      exprs.push_back(xmlToNode(c));
    }
    return std::make_shared<AndNode>(std::move(exprs));
  }
  if (name == TAG_LAMBDA) {
    std::vector<std::shared_ptr<IdentifierNode>> formals;
    auto f = node->FirstChildElement();
    if (f->Name() != std::string(TAG_FORMALS)) {
      std::terminate();
    }
    for (auto c = f->FirstChildElement(); c; c = c->NextSiblingElement()) {
      formals.push_back(std::static_pointer_cast<IdentifierNode>(xmlToNode(c)));
    }
    // Now advance past formals to the body (expressions)
    std::vector<std::shared_ptr<AstNode>> body;
    auto e = f->NextSiblingElement();
    if (e->Name() != std::string(TAG_EXPRESSIONS)) {
      std::terminate();
    }
    for (auto c = e->FirstChildElement(); c; c = c->NextSiblingElement()) {
      body.push_back(xmlToNode(c));
    }
    return std::make_shared<LambdaDefNode>(std::move(formals), std::move(body));
  }
  if (name == TAG_CALL) {
    std::vector<std::shared_ptr<AstNode>> exprs;
    for (auto c = node->FirstChildElement(); c; c = c->NextSiblingElement()) {
      exprs.push_back(xmlToNode(c));
    }
    return std::make_shared<CallNode>(std::move(exprs));
  }
  if (name == TAG_OR) {
    std::vector<std::shared_ptr<AstNode>> exprs;
    for (auto c = node->FirstChildElement(); c; c = c->NextSiblingElement()) {
      exprs.push_back(xmlToNode(c));
    }
    return std::make_shared<OrNode>(std::move(exprs));
  }
  if (name == TAG_BEGIN) {
    std::vector<std::shared_ptr<AstNode>> exprs;
    for (auto c = node->FirstChildElement(); c; c = c->NextSiblingElement()) {
      exprs.push_back(xmlToNode(c));
    }
    return std::make_shared<BeginNode>(std::move(exprs));
  }
  if (name == TAG_VECTOR) {
    std::vector<std::shared_ptr<Datum>> data;
    for (auto c = node->FirstChildElement(); c; c = c->NextSiblingElement()) {
      data.push_back(std::static_pointer_cast<Datum>(xmlToNode(c)));
    }
    return std::make_shared<VecNode>(std::move(data));
  }
  if (name == TAG_COND) {
    std::vector<Condition> conds;
    // Each child node should be a Condition
    for (auto c = node->FirstChildElement(); c; c = c->NextSiblingElement()) {
      if (c->Name() != std::string(TAG_CONDITION)) {
        std::terminate();
      }
      // Get the first child, which should be Test, and get its lone expression
      auto t = c->FirstChildElement();
      if (t->Name() != std::string(TAG_TEST)) {
        std::terminate();
      }
      auto test = xmlToNode(t->FirstChildElement());

      // Now advance past Test to the Actions, and put them into an array
      std::vector<std::shared_ptr<AstNode>> actions;
      auto a = t->NextSiblingElement();
      if (a->Name() != std::string(TAG_ACTIONS)) {
        std::terminate();
      }
      for (auto e = a->FirstChildElement(); e; e = e->NextSiblingElement()) {
        actions.push_back(xmlToNode(e));
      }
      // Make the Condition
      conds.emplace_back(test, std::move(actions));
    }
    return std::make_shared<CondNode>(std::move(conds));
  }
  if (name == TAG_EMPTY) {
    return std::make_shared<EmptyConsNode>();
  }
  if (name == TAG_CONS) {
    auto c = node->FirstChildElement();
    auto car = std::static_pointer_cast<Datum>(xmlToNode(c));
    auto cdr = std::static_pointer_cast<Datum>(xmlToNode(c->NextSiblingElement()));
    return std::make_shared<ConsNode>(car, cdr);
  }
  if (name == TAG_DEFINE_FUNC) {
    std::vector<std::shared_ptr<IdentifierNode>> ids;
    auto i = node->FirstChildElement();
    if (i->Name() != std::string(TAG_IDENTIFIERS)) {
      std::terminate();
    }
    for (auto c = i->FirstChildElement(); c; c = c->NextSiblingElement()) {
      ids.push_back(std::static_pointer_cast<IdentifierNode>(xmlToNode(c)));
    }
    // Now advance past formals to the body (expressions)
    std::vector<std::shared_ptr<AstNode>> body;
    auto e = i->NextSiblingElement();
    if (e->Name() != std::string(TAG_EXPRESSIONS)) {
      std::terminate();
    }
    for (auto c = e->FirstChildElement(); c; c = c->NextSiblingElement()) {
      body.push_back(xmlToNode(c));
    }
    return std::make_shared<DefineFuncNode>(std::move(ids), std::move(body));
  }
  if (name == TAG_LET) {
    std::vector<LetDef> vars;
    auto b = node->FirstChildElement();
    if (b->Name() != std::string(TAG_BINDINGS)) {
      std::terminate();
    }
    for (auto ld = b->FirstChildElement(); ld; ld = ld->NextSiblingElement()) {
      if (ld->Name() != std::string(TAG_BINDING)) {
        std::terminate();
      }
      auto c = ld->FirstChildElement();
      auto id = std::static_pointer_cast<IdentifierNode>(xmlToNode(c));
      auto val = xmlToNode(c->NextSiblingElement());
      vars.emplace_back(id, val);
    }
    std::vector<std::shared_ptr<AstNode>> body;
    b = b->NextSiblingElement();
    if (b->Name() != std::string(TAG_ACTIONS)) {
      std::terminate();
    }
    for (auto c = b->FirstChildElement(); c; c = c->NextSiblingElement()) {
      body.push_back(xmlToNode(c));
    }
    return std::make_shared<LetNode>(std::move(vars), std::move(body));
  }
  // unreachable!
  std::terminate();
}

/// Convert an XML string into a forest of AST nodes
///
/// @param xml The XML string to parse
///
/// @return A vector of AstNodes reconstituted from the XML
std::vector<std::shared_ptr<AstNode>> xmlToAst(std::string xml) {
  // Parse the document
  tinyxml2::XMLDocument doc;
  doc.Parse(xml.c_str(), xml.length());
  auto root = doc.RootElement();
  // Each top-level element should become an entry in the forest
  std::vector<std::shared_ptr<AstNode>> forest;
  for (auto *e = root->FirstChildElement(); e; e = e->NextSiblingElement()) {
    forest.push_back(xmlToNode(e));
  }
  return forest;
}
