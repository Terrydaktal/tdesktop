/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "core/photo_drag_file.h"

#include "base/basic_types.h"

#include <chrono>
#include <memory>

#include <QtCore/QCoreApplication>
#include <QtCore/QMimeData>
#include <QtCore/QSaveFile>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtCore/QUrl>
#include <QtGui/QImage>

namespace Core {
namespace {

constexpr auto kPhotoDragFileLifetime = std::chrono::hours(1);

[[nodiscard]] QString PhotoDragFileMime() {
	return u"application/x-td-photo-drag-file"_q;
}

} // namespace

void AddPhotoDragFile(
		QMimeData &mime,
		const QImage &image,
		const QByteArray &bytes) {
	if (mime.hasUrls() || image.isNull()) {
		return;
	}
	auto directory = std::make_unique<QTemporaryDir>();
	if (!directory->isValid()) {
		return;
	}
	const auto jpeg = bytes.startsWith("\xff\xd8\xff");
	const auto path = directory->filePath(jpeg
		? u"Telegram Photo.jpg"_q
		: u"Telegram Photo.png"_q);
	auto file = QSaveFile(path);
	if (!file.open(QIODevice::WriteOnly)
		|| !(jpeg ? (file.write(bytes) == bytes.size()) : image.save(&file, "PNG"))
		|| !file.commit()) {
		return;
	}
	mime.setUrls({ QUrl::fromLocalFile(path) });
	mime.setData(PhotoDragFileMime(), "1");

	// A recipient can read the file after the drag has returned.
	QTimer::singleShot(
		kPhotoDragFileLifetime,
		QCoreApplication::instance(),
		[directory = std::move(directory)]() mutable { directory.reset(); });
}

bool HasPhotoDragFileFallback(const QMimeData &mime) {
	return mime.hasFormat(PhotoDragFileMime()) && mime.hasImage();
}

} // namespace Core
