/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "history/history_translation.h"

#include "data/data_changes.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "history/history.h"
#include "main/main_session.h"
#include "storage/storage_account.h"

namespace {

using UpdateFlag = Data::HistoryUpdate::Flag;

std::string GroupAutoTranslateKey(not_null<PeerData*> peer) {
	return "group-auto-translate:" + std::to_string(peer->id.value);
}

} // namespace

bool GroupAutoTranslateEnabled(not_null<PeerData*> peer) {
	return (peer->isChat() || peer->isMegagroup())
		&& !peer->isMonoforum()
		&& peer->session().local().readPref<bool>(GroupAutoTranslateKey(peer));
}

void SetGroupAutoTranslate(not_null<PeerData*> peer, bool enabled) {
	auto &local = peer->session().local();
	const auto key = GroupAutoTranslateKey(peer);
	if (enabled) {
		local.writePref<bool>(key, true);
	} else {
		local.clearPref(key);
	}
	if (const auto history = peer->owner().historyLoaded(peer)) {
		if (!enabled) {
			history->translateTo({});
		}
		peer->session().changes().historyUpdated(
			history,
			UpdateFlag::TranslatedTo);
	}
}

HistoryTranslation::HistoryTranslation(
	not_null<History*> history,
	const LanguageId &offerFrom)
: _history(history) {
	this->offerFrom(offerFrom);
}

void HistoryTranslation::offerFrom(LanguageId id) {
	if (_offerFrom == id) {
		return;
	}
	_offerFrom = id;
	auto &changes = _history->session().changes();
	changes.historyUpdated(_history, UpdateFlag::TranslateFrom);
}

LanguageId HistoryTranslation::offeredFrom() const {
	return _offerFrom;
}

void HistoryTranslation::translateTo(LanguageId id) {
	if (_translatedTo == id) {
		return;
	}
	_translatedTo = id;
	auto &changes = _history->session().changes();
	changes.historyUpdated(_history, UpdateFlag::TranslatedTo);
}

LanguageId HistoryTranslation::translatedTo() const {
	return _translatedTo;
}
