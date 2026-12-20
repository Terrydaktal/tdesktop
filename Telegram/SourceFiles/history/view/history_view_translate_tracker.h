/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "mtproto/sender.h"
#include "spellcheck/spellcheck_types.h"

class History;
class HistoryItem;
namespace Ui {
class TranslateProvider;
} // namespace Ui

namespace HistoryView {

class Element;
class TranslationPanel;

class TranslateTracker final {
public:
	TranslateTracker(not_null<History*> history, Fn<void()> refreshHover);
	~TranslateTracker();

	[[nodiscard]] bool enoughForRecognition() const;
	void startBunch();
	bool add(not_null<Element*> view);
	bool add(not_null<HistoryItem*> item);
	void finishBunch();

	void addBunchFromBlocks();
	void addBunchFrom(const std::vector<not_null<Element*>> &views);
	void updateHover(not_null<QWidget*> parent, Element *view, QPoint origin);
	void hideHover();

private:
	using MaybeLanguageId = std::variant<QString, LanguageId>;
	struct ItemForRecognize {
		uint64 generation = 0;
		MaybeLanguageId id;
	};
	struct ItemToRequest {
		int length = 0;
		bool rich = false;
	};

	void setup();
	bool add(not_null<HistoryItem*> item, bool skipDependencies);
	void recognizeCollected();
	void trackSkipLanguages();
	void trackTranslationDisabled();
	void checkRecognized();
	void checkRecognized(const std::vector<LanguageId> &skip);
	void applyLimit();
	void requestSome();
	void requestSomeRich(LanguageId to, PeerId peerId);
	void cancelToRequest();
	void cancelSentRequest();
	void stopAndRevert();
	void switchTranslation(not_null<HistoryItem*> item, LanguageId id);

	const not_null<History*> _history;
	Fn<void()> _refreshHover;
	std::unique_ptr<TranslationPanel> _panel;
	const std::unique_ptr<Ui::TranslateProvider> _provider;
	MTP::Sender _api;
	bool _trackingLanguage = false;
	bool _groupAutoTranslate = false;
	std::vector<LanguageId> _skipLanguages;
	base::flat_map<FullMsgId, ItemForRecognize> _itemsForRecognize;
	uint64 _generation = 0;
	LanguageId _bunchTranslatedTo;
	int _limit = 0;
	int _addedInBunch = -1;
	bool _allLoaded = false;

	base::flat_map<not_null<HistoryItem*>, LanguageId> _switchTranslations;
	base::flat_map<FullMsgId, ItemToRequest> _itemsToRequest;
	std::vector<FullMsgId> _requested;
	uint64 _requestToken = 0;
	bool _requestInProcess = false;

	rpl::lifetime _trackingLifetime;
	rpl::lifetime _lifetime;

};

} // namespace HistoryView

