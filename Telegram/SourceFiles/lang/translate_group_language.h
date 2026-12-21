#pragma once

#include "spellcheck/spellcheck_types.h"

namespace Lang {

[[nodiscard]] LanguageId RecognizeGroupLanguage(QStringView text);

} // namespace Lang
