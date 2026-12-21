#include "lang/translate_group_language.h"

#include "base/basic_types.h"
#include "spellcheck/platform/platform_language.h"

#include <QtCore/QFile>
#include <fasttext.h>
#include <sstream>

namespace Lang {
namespace {

class GroupLanguageDetector final : private fasttext::FastText {
public:
	GroupLanguageDetector() {
		auto file = QFile(u":/fasttext/lid.176.ftz"_q);
		if (!file.open(QIODevice::ReadOnly)) {
			return;
		}
		auto stream = std::istringstream(file.readAll().toStdString());
		if (checkModel(stream)) {
			loadModel(stream);
		}
	}

	[[nodiscard]] LanguageId recognize(QStringView text) const {
		if (!model_) {
			return {};
		}
		auto line = text.toUtf8();
		line.replace('\n', ' ');
		line.append('\n');
		auto stream = std::istringstream(line.toStdString());
		auto result = std::vector<std::pair<fasttext::real, std::string>>();
		predictLine(stream, result, 1, 0.);
		if (result.empty()) {
			return {};
		}
		const auto label = QString::fromStdString(result.front().second);
		const auto code = QStringView(label).sliced(args_->label.size());
		return { QLocale::codeToLanguage(code) };
	}

};

} // namespace

LanguageId RecognizeGroupLanguage(QStringView text) {
	if (text.trimmed().isEmpty()) {
		return {};
	}
	static const auto detector = GroupLanguageDetector();
	const auto result = detector.recognize(text);
	return result ? result : Platform::Language::Recognize(text);
}

} // namespace Lang
