#pragma once

#include <QString>
#include <stdexcept>

namespace pinnote {

/// Raised for every unrecoverable storage problem.
class DatabaseError : public std::runtime_error
{
  public:
    explicit DatabaseError(const QString& message);

    const QString& message() const noexcept { return m_message; }

  private:
    QString m_message;
};

} // namespace pinnote
