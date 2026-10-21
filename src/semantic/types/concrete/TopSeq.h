#pragma once

#include "TopCons.h"
#include <memory>
#include <string>
#include <vector>

class TopTypeVisitor;

/*!
 * \class TopSeq
 *
 * \brief A proper type representing a sequence of elements of one type.
 *
 * In SOP programs, `[e1, ..., en]` produces a sequence.  The single type
 * argument is the element type, so `[1, 2]` has type `Seq(int)`.
 */
class TopSeq : public TopCons {
public:
  TopSeq() = delete;
  TopSeq(std::shared_ptr<TopType> elementType);

  std::shared_ptr<TopType> getElementType() const;

  bool operator==(const TopType &other) const override;
  bool operator!=(const TopType &other) const;

  void accept(TopTypeVisitor *visitor) override;

  // ========== Solver-facing interface ==========
  std::string getFunctor() const override { return "Seq"; }
  std::size_t arity() const override { return 1; }

  // ========== TopType structural interface ==========
  std::shared_ptr<TopType> withChildTypes(
      std::vector<std::shared_ptr<TopType>> children) const override;

protected:
  std::ostream &print(std::ostream &out) const override;
};
