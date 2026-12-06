/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

class QByteArray;
class QImage;
class QMimeData;

namespace Core {

void AddPhotoDragFile(
	QMimeData &mime,
	const QImage &image,
	const QByteArray &bytes);
[[nodiscard]] bool HasPhotoDragFileFallback(const QMimeData &mime);

} // namespace Core
