#include "pinnote/database/DatabaseError.h"

namespace pinnote {

DatabaseError::DatabaseError(const QString& message)
    : std::runtime_error(message.toStdString()), m_message(message)
{
}

} // namespace pinnote
