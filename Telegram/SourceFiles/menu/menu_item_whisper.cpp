#include "menu/menu_item_whisper.h"

#include "base/call_delayed.h"
#include "base/platform/base_platform_info.h"
#include "chat_helpers/compose/compose_show.h"
#include "data/data_document.h"
#include "data/data_document_media.h"
#include "data/data_media_types.h"
#include "data/data_session.h"
#include "history/history_item.h"
#include "lang/lang_keys.h"
#include "main/main_account.h"
#include "main/main_session.h"
#include "media/streaming/media_streaming_loader.h"
#include "media/streaming/media_streaming_reader.h"
#include "storage/streamed_file_downloader.h"
#include "ui/widgets/popup_menu.h"
#include "window/window_session_controller.h"
#include "styles/style_menu_icons.h"
#include "styles/style_widgets.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QPointer>
#include <QtCore/QProcess>
#include <QtCore/QTemporaryDir>

namespace Menu {
namespace {

constexpr auto kPasteRefused = 3;

[[nodiscard]] DocumentData *TranscribableVoice(HistoryItem *item) {
	if (!item
		|| !item->isRegular()
		|| item->isSending()
		|| !item->allowsMediaDownloadControls()) {
		return nullptr;
	}
	const auto media = item->media();
	const auto document = media ? media->document() : nullptr;
	return (document && document->isVoiceMessage() && !document->forbidsFileSave())
		? document
		: nullptr;
}

class WhisperTranscription final : public QObject {
public:
	explicit WhisperTranscription(std::shared_ptr<ChatHelpers::Show> show);

	void start(
		not_null<DocumentData*> document,
		FullMsgId itemId,
		const QString &helper);

private:
	void transcribe(const QString &helper, const QString &path);
	void fail();

	const std::shared_ptr<ChatHelpers::Show> _show;
	QTemporaryDir _directory;
	QProcess _process;
	std::unique_ptr<Storage::StreamedFileDownloader> _download;
	rpl::lifetime _lifetime;

};

WhisperTranscription::WhisperTranscription(
	std::shared_ptr<ChatHelpers::Show> show)
: QObject(QCoreApplication::instance())
, _show(std::move(show)) {
	connect(&_process, &QProcess::errorOccurred, this, [=](
			QProcess::ProcessError error) {
		if (error == QProcess::FailedToStart) {
			fail();
		}
	});
	connect(&_process, &QProcess::finished, this, [=](
			int code,
			QProcess::ExitStatus status) {
		if (status == QProcess::NormalExit && code == kPasteRefused) {
			_show->showToast(tr::lng_whisper_paste_failed(tr::now));
		} else if (status != QProcess::NormalExit || code != 0) {
			fail();
			return;
		}
		deleteLater();
	});
}

void WhisperTranscription::start(
		not_null<DocumentData*> document,
		FullMsgId itemId,
		const QString &helper) {
	document->session().account().sessionChanges(
	) | rpl::on_next([=](Main::Session *) {
		_lifetime.destroy();
		_download = nullptr;
		deleteLater();
	}, _lifetime);

	_show->showToast(tr::lng_whisper_transcribing(tr::now));
	const auto downloaded = document->filepath(true);
	if (!downloaded.isEmpty()) {
		transcribe(helper, downloaded);
		return;
	}
	if (!_directory.isValid()) {
		fail();
		return;
	}
	const auto path = _directory.filePath(u"voice.ogg"_q);
	const auto media = document->activeMediaView();
	const auto bytes = media ? media->bytes() : QByteArray();
	if (!bytes.isEmpty()) {
		auto file = QFile(path);
		if (!file.open(QIODevice::WriteOnly)
			|| file.write(bytes) != bytes.size()
			|| !file.flush()) {
			fail();
			return;
		}
		file.close();
		transcribe(helper, path);
		return;
	}

	auto loader = document->createStreamingLoader(itemId, true);
	if (!loader) {
		fail();
		return;
	}
	_download = document->createStreamedDownloader(
		std::make_shared<Media::Streaming::Reader>(std::move(loader)),
		itemId,
		std::nullopt,
		path,
		document->saveToCache() ? LoadToCacheAsWell : LoadToFileOnly,
		LoadFromCloudOrLocal,
		false);
	_download->updates(
	) | rpl::on_next_error_done(
		[] {},
		[=](FileLoader::Error) { fail(); },
		[=] {
			if (_download->cancelled()) {
				fail();
			} else {
				transcribe(helper, path);
			}
		},
		_lifetime);
	_download->start();
}

void WhisperTranscription::transcribe(
		const QString &helper,
		const QString &path) {
	_process.setStandardOutputFile(QProcess::nullDevice());
	_process.setStandardErrorFile(QProcess::nullDevice());
	_process.start(helper, { path });
}

void WhisperTranscription::fail() {
	_show->showToast(tr::lng_whisper_transcribe_failed(tr::now));
	deleteLater();
}

}

void AddWhisperTranscribeAction(
		not_null<Ui::PopupMenu*> menu,
		not_null<HistoryItem*> item,
		not_null<Window::SessionController*> controller) {
	if (!Platform::IsLinux() || !TranscribableVoice(item)) {
		return;
	}
	const auto helper = QDir::home().filePath(
		u"Dev/dictation/whisper/transcribe-and-type.py"_q);
	const auto info = QFileInfo(helper);
	if (!info.isFile() || !info.isExecutable()) {
		return;
	}
	const auto itemId = item->fullId();
	menu->addAction(
		tr::lng_context_transcribe_whisper(tr::now),
		base::fn_delayed(st::defaultDropdownMenu.menu.ripple.hideDuration,
			controller.get(),
			[=] {
				const auto document = TranscribableVoice(
					controller->session().data().message(itemId));
				if (!document) {
					return;
				}
				const auto show = controller->uiShow();
				static auto active = QPointer<WhisperTranscription>();
				if (active) {
					show->showToast(tr::lng_whisper_transcription_busy(tr::now));
					return;
				}
				active = new WhisperTranscription(show);
				active->start(document, itemId, helper);
			}),
		&st::menuIconTranslate);
}

}
