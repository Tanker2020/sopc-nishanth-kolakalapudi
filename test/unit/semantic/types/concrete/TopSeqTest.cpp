#include "TopSeq.h"
#include "ASTVariableExpr.h"
#include "Substituter.h"
#include "TopInt.h"
#include "TopOwningRef.h"
#include "TopVar.h"
#include "UnificationError.h"
#include "Unifier.h"

#include <catch2/catch_test_macros.hpp>

#include <sstream>

TEST_CASE("TopSeq: compares by element type", "[TopSeq]") {
  TopSeq ints(std::make_shared<TopInt>());
  REQUIRE(ints == TopSeq(std::make_shared<TopInt>()));
  REQUIRE_FALSE(
      ints == TopSeq(std::make_shared<TopOwningRef>(std::make_shared<TopInt>())));
  REQUIRE_FALSE(ints == TopOwningRef(std::make_shared<TopInt>()));
}

TEST_CASE("TopSeq: is a one-argument Seq constructor", "[TopSeq]") {
  TopSeq ints(std::make_shared<TopInt>());
  REQUIRE(ints.getFunctor() == "Seq");
  REQUIRE(ints.arity() == 1);
  REQUIRE(*ints.getElementType() == TopInt());
}

TEST_CASE("TopSeq: prints as Seq(T)", "[TopSeq]") {
  TopSeq nested(std::make_shared<TopSeq>(std::make_shared<TopInt>()));
  std::stringstream stream;
  stream << nested;
  REQUIRE(stream.str() == "Seq(Seq(int))");
}

TEST_CASE("TopSeq: rebuilds from child types", "[TopSeq]") {
  TopSeq ints(std::make_shared<TopInt>());
  auto rebuilt = ints.withChildTypes({std::make_shared<TopInt>()});
  REQUIRE(*rebuilt == ints);
  REQUIRE_THROWS_AS(ints.withChildTypes({}), std::invalid_argument);
}

TEST_CASE("TopSeq: substitutes inside the element type", "[TopSeq]") {
  ASTVariableExpr x("x");
  auto var = std::make_shared<TopVar>(&x);
  TopSeq seqOfVar(var);
  auto result =
      Substituter::substitute(&seqOfVar, var.get(), std::make_shared<TopInt>());
  REQUIRE(*result == TopSeq(std::make_shared<TopInt>()));
}

TEST_CASE("TopSeq: unifies element types", "[TopSeq]") {
  ASTVariableExpr x("x");
  auto var = std::make_shared<TopVar>(&x);
  auto seqOfVar = std::make_shared<TopSeq>(var);
  auto ints = std::make_shared<TopSeq>(std::make_shared<TopInt>());

  SECTION("Seq(x) with Seq(int) solves x to int") {
    Unifier unifier;
    unifier.unify(seqOfVar, ints);
    REQUIRE(*unifier.inferred(var) == TopInt());
  }

  SECTION("a sequence does not unify with an owning reference") {
    Unifier unifier;
    REQUIRE_THROWS_AS(
        unifier.unify(ints, std::make_shared<TopOwningRef>(
                                std::make_shared<TopInt>())),
        UnificationError);
  }
}
