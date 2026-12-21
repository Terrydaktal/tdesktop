/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "history/view/history_view_translate_tracker.h"

#include "api/api_transcribes.h"
#include "apiwrap.h"
#include "base/timer.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "data/data_changes.h"
#include "data/data_channel.h"
#include "data/data_flags.h"
#include "data/data_peer.h"
#include "data/data_peer_values.h" // Data::AmPremiumValue.
#include "data/data_session.h"
#include "history/view/history_view_element.h"
#include "history/view/history_view_message.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_components.h"
#include "history/history_translation.h"
#include "iv/iv_rich_page.h"
#include "lang/translate_group_language.h"
#include "lang/translate_provider.h"
#include "main/main_session.h"
#include "spellcheck/platform/platform_language.h"
#include "ui/painter.h"

#include "styles/style_chat.h"

#include <QtGui/QScreen>
#include <QtGui/QWheelEvent>
#include <QtGui/QWindow>
#include <QtWidgets/QWidget>

#if QT_VERSION >= QT_VERSION_CHECK(6, 11, 0) && defined QT_FEATURE_wayland && QT_CONFIG(wayland) && !defined DESKTOP_APP_DISABLE_PRIVATE_QT_API
#include <qpa/qplatformwindow_p.h>
#endif

namespace HistoryView {
namespace {

constexpr auto kEnoughForRecognition = 10;
constexpr auto kEnoughForTranslation = 6;
constexpr auto kMaxCheckInBunch = 100;
constexpr auto kRequestLengthLimit = 24 * 1024;
constexpr auto kRequestCountLimit = 20;

[[nodiscard]] bool SameTranslation(const QString &a, const QString &b) {
	const auto normalized = [](const QString &text) {
		return text | ranges::views::filter([](QChar ch) {
			return !ch.isSpace() && !ch.isPunct();
		}) | ranges::views::transform([](QChar ch) {
			return ch.toCaseFolded();
		});
	};
	return ranges::equal(normalized(a), normalized(b));
}

[[nodiscard]] QString HoverTranslation(not_null<Element*> view) {
	const auto textItem = view->textItem();
	const auto item = textItem ? textItem : view->data().get();
	const auto translation = item->translation();
	if (!translation
		|| !translation->hoverOnly
		|| translation->to != item->history()->translatedTo()
		|| SameTranslation(translation->text.text, item->originalText().text)
		|| !item->computeUnavailableReason().isEmpty()) {
		return {};
	}
	const auto spoiler = [](const EntityInText &entity) {
		return entity.type() == EntityType::Spoiler;
	};
	return (ranges::any_of(item->originalText().entities, spoiler)
		|| ranges::any_of(translation->text.entities, spoiler))
		? QString()
		: translation->text.text;
}

} // namespace

class TranslationPanel final : public QWidget {
public:
	TranslationPanel(not_null<QWidget*> parent, Fn<void()> refreshHover)
	: QWidget(parent, Qt::ToolTip | Qt::FramelessWindowHint
		| Qt::NoDropShadowWindowHint | Qt::WindowDoesNotAcceptFocus)
	, _refresh(std::move(refreshHover))
	, _show([=] { present(); })
	, _hide([=] {
		if (!_overMessage && !underMouse()) {
			hide();
		}
	}) {
		setAttribute(Qt::WA_ShowWithoutActivating);
		setAttribute(Qt::WA_TranslucentBackground);
		parent->installEventFilter(this);
		parent->window()->installEventFilter(this);
	}

	void display(QRect anchor, const QString &text) {
		_overMessage = true;
		_hide.cancel();
		if (_anchor == anchor && _text == text
			&& (isVisible() || _show.isActive())) {
			return;
		}
		hide();
		_anchor = anchor;
		_text = text;
		_show.callOnce(350);
	}

	void dismiss() {
		_overMessage = false;
		_refresh.cancel();
		_show.cancel();
		_hide.cancel();
		hide();
	}

	void leaveMessage() {
		_overMessage = false;
		_refresh.cancel();
		_show.cancel();
		if (isVisible() && !underMouse() && !_hide.isActive()) {
			_hide.callOnce(180);
		}
	}

private:
	bool eventFilter(QObject *object, QEvent *event) override {
		switch (event->type()) {
		case QEvent::Move:
		case QEvent::Resize:
		case QEvent::WindowActivate:
			if (isVisible()) {
				hide();
			}
			if (parentWidget()->underMouse()) {
				_refresh.callOnce(0);
			}
			break;
		case QEvent::Hide:
		case QEvent::WindowDeactivate:
			dismiss();
			break;
		}
		return false;
	}

	void enterEvent(QEnterEvent *event) override {
		_hide.cancel();
	}

	void leaveEvent(QEvent *event) override {
		if (!_overMessage) {
			_hide.callOnce(180);
		}
	}

	void present() {
		const auto parent = parentWidget();
		if (!_overMessage || !parent->isVisible() || !parent->underMouse()) {
			return;
		}
		const auto bubble = _anchor.translated(parent->mapToGlobal(QPoint()));
		const auto screen = parent->screen()->availableGeometry();
		const auto gap = st::msgPadding.left();
		const auto right = screen.right() - bubble.right() - gap;
		const auto left = bubble.left() - screen.left() - gap;
		_label = Ui::Text::String(
			st::messageTextStyle,
			_text,
			kPlainTextOptions,
			1);
		const auto desired = std::clamp(
			_label.maxWidth() + gap + st::msgPadding.right(),
			st::msgMinWidth,
			std::max(st::msgMaxWidth, bubble.width()));
		const auto onRight = right >= desired || right >= left;
		const auto available = onRight ? right : left;
		const auto w = std::min(desired, std::max(st::msgMinWidth, available));
		const auto h = std::min(bubble.height(), screen.height());
		const auto x = onRight
			? bubble.right() + 1 + gap
			: bubble.left() - gap - w;
		const auto y = std::clamp(
			bubble.top(),
			screen.top(),
			screen.bottom() + 1 - h);
		setGeometry(x, y, w, h);
		_scroll = 0;
		const auto inner = rect().marginsRemoved(st::msgPadding);
		_maxScroll = std::max(
			0,
			_label.countHeight(inner.width()) - inner.height());
#if QT_VERSION >= QT_VERSION_CHECK(6, 11, 0) && defined QT_FEATURE_wayland && QT_CONFIG(wayland) && !defined DESKTOP_APP_DISABLE_PRIVATE_QT_API
		using namespace QNativeInterface::Private;
		create();
		if (const auto native
				= windowHandle()->nativeInterface<QWaylandWindow>()) {
			const auto anchor = bubble.adjusted(-gap, 0, gap, 0);
			native->setParentControlGeometry(
				anchor.translated(-parent->window()->mapToGlobal(QPoint())));
			native->setExtendedWindowType(QWaylandWindow::SubMenu);
		}
#endif
		show();
	}

	void wheelEvent(QWheelEvent *event) override {
		const auto pixels = event->pixelDelta().y();
		const auto delta = pixels
			? pixels
			: event->angleDelta().y() * st::msgFont->height / 40;
		_scroll = std::clamp(_scroll - delta, 0, _maxScroll);
		update();
	}

	void paintEvent(QPaintEvent *event) override {
		auto p = QPainter(this);
		p.setRenderHint(QPainter::Antialiasing);
		p.setPen(st::msgInDateFg->c);
		p.setBrush(st::msgInBg->c);
		p.drawRoundedRect(
			QRectF(rect()).adjusted(.5, .5, -.5, -.5),
			st::bubbleRadiusLarge,
			st::bubbleRadiusLarge);
		const auto inner = rect().marginsRemoved(st::msgPadding);
		if (_maxScroll) {
			const auto h = inner.height();
			const auto thumb = std::max(
				st::lineWidth * 4,
				h * h / (h + _maxScroll));
			const auto y = inner.y() + (h - thumb) * _scroll / _maxScroll;
			p.fillRect(
				width() - st::lineWidth * 5,
				y,
				st::lineWidth * 2,
				thumb,
				st::msgInDateFg->c);
		}
		p.setClipRect(inner);
		p.setPen(st::historyTextInFg->c);
		_label.draw(p, {
			.position = inner.topLeft() - QPoint(0, _scroll),
			.availableWidth = inner.width(),
		});
	}

	base::Timer _refresh;
	base::Timer _show;
	base::Timer _hide;
	bool _overMessage = false;
	QRect _anchor;
	QString _text;
	Ui::Text::String _label;
	int _scroll = 0;
	int _maxScroll = 0;
};

void TranslateTracker::updateHover(
		not_null<QWidget*> parent,
		Element *view,
		QPoint origin) {
	const auto message = _groupAutoTranslate
		? dynamic_cast<Message*>(view)
		: nullptr;
	const auto text = message ? HoverTranslation(message) : QString();
	if (text.isEmpty()) {
		if (_panel) {
			_panel->leaveMessage();
		}
		return;
	}
	if (!_panel) {
		_panel = std::make_unique<TranslationPanel>(
			parent,
			std::move(_refreshHover));
	}
	_panel->display(message->translationGeometry().translated(origin), text);
}

void TranslateTracker::hideHover() {
	if (_panel) {
		_panel->dismiss();
	}
}

TranslateTracker::TranslateTracker(
	not_null<History*> history,
	Fn<void()> refreshHover)
: _history(history)
, _refreshHover(std::move(refreshHover))
, _provider(Ui::CreateTranslateProvider(&_history->session()))
, _api(&_history->session().mtp())
, _limit(kEnoughForRecognition) {
	setup();
}

TranslateTracker::~TranslateTracker() {
	cancelToRequest();
	cancelSentRequest();
}

void TranslateTracker::setup() {
	const auto peer = _history->peer;
	peer->updateFull();

	const auto channel = peer->asChannel();
	auto autoTranslationValue = (channel
		? (channel->flagsValue() | rpl::type_erased)
		: rpl::single(Data::Flags<ChannelDataFlags>::Change({}, {}))
		) | rpl::map([=](Data::Flags<ChannelDataFlags>::Change data) {
		return (data.value & ChannelDataFlag::AutoTranslation);
	}) | rpl::distinct_until_changed();

	using namespace rpl::mappers;
	auto nativeTracking = rpl::combine(
		Core::App().settings().translateChatEnabledValue(),
		Data::AmPremiumValue(&_history->session()),
		std::move(autoTranslationValue),
		_1 && (_2 || _3));
	auto groupAutoTranslate = _history->session().changes().historyFlagsValue(
		_history,
		Data::HistoryUpdate::Flag::TranslatedTo
	) | rpl::map([=] {
		return GroupAutoTranslateEnabled(peer);
	});
	rpl::combine(
		std::move(nativeTracking),
		std::move(groupAutoTranslate)
	) | rpl::distinct_until_changed(
	) | rpl::on_next([=](bool tracking, bool group) {
		_trackingLifetime.destroy();
		hideHover();
		_trackingLanguage = tracking || group;
		if (!_trackingLanguage) {
			checkRecognized({});
		}
		if (!_trackingLanguage || (_groupAutoTranslate && !group)) {
			stopAndRevert();
		}
		if (_groupAutoTranslate != group) {
			_itemsForRecognize.clear();
			_groupAutoTranslate = group;
		}
		if (_trackingLanguage) {
			recognizeCollected();
			if (group && !_history->translatedTo()) {
				const auto to = Core::App().settings().translateTo();
				_history->translateTo(to);
				if (const auto migrated = _history->migrateFrom()) {
					migrated->translateTo(to);
				}
			}
			trackSkipLanguages();
			if (!group) {
				trackTranslationDisabled();
			}
		}
	}, _lifetime);
}

bool TranslateTracker::enoughForRecognition() const {
	return _itemsForRecognize.size() >= kEnoughForRecognition;
}

void TranslateTracker::startBunch() {
	_addedInBunch = 0;
	_bunchTranslatedTo = _history->translatedTo();
	++_generation;
}

bool TranslateTracker::add(not_null<Element*> view) {
	const auto item = view->data();
	const auto only = view->isOnlyEmojiAndSpaces();
	if (only != OnlyEmojiAndSpaces::Unknown) {
		item->cacheOnlyEmojiAndSpaces(only == OnlyEmojiAndSpaces::Yes);
	}
	return add(item, false);
}

bool TranslateTracker::add(not_null<HistoryItem*> item) {
	return add(item, false);
}

bool TranslateTracker::add(
		not_null<HistoryItem*> item,
		bool skipDependencies) {
	Expects(_addedInBunch >= 0);

	if (_groupAutoTranslate
		&& item->history() != _history
		&& item->history() != _history->migrateFrom()) {
		return false;
	}
	if ((item->out()
			&& !_groupAutoTranslate
			&& !item->history()->peer->autoTranslation())
		|| item->isService()
		|| !item->isRegular()
		|| item->isOnlyEmojiAndSpaces()) {
		return false;
	}
	if (!skipDependencies) {
		if (const auto reply = item->Get<HistoryMessageReply>()) {
			if (const auto to = reply->resolvedMessage.get()) {
				add(to, true);
			}
		}
#if 0 // I hope this is not needed, although I'm not sure.
		if (item->groupId()) {
			if (const auto group = _history->owner().groups().find(item)) {
				for (const auto &other : group->items) {
					if (other != item) {
						add(other, true);
					}
				}
			}
		}
#endif
	}
	const auto id = item->fullId();
	auto i = _itemsForRecognize.find(id);
	if (i == end(_itemsForRecognize)) {
		const auto &text = item->originalText().text;
		i = _itemsForRecognize.emplace(id, ItemForRecognize{
			.generation = _generation,
			.id = (_groupAutoTranslate
				? Lang::RecognizeGroupLanguage(text)
				: _trackingLanguage
				? Platform::Language::Recognize(text)
				: MaybeLanguageId{ text }),
		}).first;
		++_addedInBunch;
	} else {
		i->second.generation = _generation;
	}
	auto to = _bunchTranslatedTo;
	if (to && _groupAutoTranslate) {
		const auto from = std::get<LanguageId>(i->second.id);
		if (from == to || ranges::contains(_skipLanguages, from)) {
			to = {};
		}
	}
	const auto translation = item->translation();
	if (item->translationShowRequiresCheck(to)
		|| (translation && translation->used
			&& translation->hoverOnly != _groupAutoTranslate)) {
		_switchTranslations[item] = to;
	}
	return true;
}

void TranslateTracker::switchTranslation(
		not_null<HistoryItem*> item,
		LanguageId id) {
	_history->session().api().transcribes().checkSummaryToTranslate(
		item->fullId());
	if (item->translationShowRequiresRequest(id)) {
		_itemsToRequest.emplace(item->fullId(), ItemToRequest{
			.length = int(item->originalText().text.size()),
			.rich = (_provider->supportsMessageId()
				&& (item->richPage() != nullptr)),
		});
	}
}

void TranslateTracker::finishBunch() {
	if (_addedInBunch > 0) {
		accumulate_max(_limit, _addedInBunch + kEnoughForRecognition);
		_addedInBunch = -1;
		applyLimit();
		if (_trackingLanguage && !_groupAutoTranslate) {
			checkRecognized();
		}
	}
	if (!_switchTranslations.empty()) {
		auto switching = base::take(_switchTranslations);
		for (const auto &[item, id] : switching) {
			switchTranslation(item, id);
		}
		_switchTranslations = std::move(switching);
		_switchTranslations.clear();
	}
	requestSome();
}

void TranslateTracker::addBunchFromBlocks() {
	if (enoughForRecognition()) {
		return;
	}
	startBunch();
	const auto guard = gsl::finally([&] {
		finishBunch();
	});

	auto check = kMaxCheckInBunch;
	for (const auto &block : _history->blocks) {
		for (const auto &view : block->messages) {
			if (!check-- || (add(view.get()) && enoughForRecognition())) {
				return;
			}
		}
	}
}

void TranslateTracker::addBunchFrom(
		const std::vector<not_null<Element*>> &views) {
	if (enoughForRecognition()) {
		return;
	}
	startBunch();
	const auto guard = gsl::finally([&] {
		finishBunch();
	});

	auto check = kMaxCheckInBunch;
	for (const auto &view : views) {
		if (!check-- || (add(view.get()) && enoughForRecognition())) {
			return;
		}
	}
}

void TranslateTracker::cancelToRequest() {
	if (!_itemsToRequest.empty()) {
		const auto owner = &_history->owner();
		for (const auto &[id, entry] : base::take(_itemsToRequest)) {
			if (const auto item = owner->message(id)) {
				item->translationShowRequiresRequest({});
			}
		}
	}
}

void TranslateTracker::cancelSentRequest() {
	if (_requestInProcess) {
		const auto owner = &_history->owner();
		for (const auto &id : base::take(_requested)) {
			if (const auto item = owner->message(id)) {
				item->translationShowRequiresRequest({});
			}
		}
		++_requestToken;
		_requestInProcess = false;
	}
}

void TranslateTracker::stopAndRevert() {
	cancelToRequest();
	cancelSentRequest();
	const auto owner = &_history->owner();
	for (const auto &[id, entry] : _itemsForRecognize) {
		if (const auto item = owner->message(id)) {
			if (item->translation()
				&& item->translationShowRequiresCheck({})) {
				item->translationShowRequiresRequest({});
			}
		}
	}
	_history->translateTo({});
	if (const auto migrated = _history->migrateFrom()) {
		migrated->translateTo({});
	}
}

void TranslateTracker::requestSome() {
	if (_requestInProcess || _itemsToRequest.empty()) {
		return;
	}
	const auto to = _history->translatedTo();
	if (!to) {
		cancelToRequest();
		return;
	}
	_requested.clear();
	_requested.reserve(_itemsToRequest.size());
	const auto session = &_history->session();
	const auto peerId = _itemsToRequest.back().first.peer;
	const auto rich = _itemsToRequest.back().second.rich;
	auto length = 0;
	for (auto i = _itemsToRequest.end(); i != _itemsToRequest.begin();) {
		--i;
		if (i->first.peer != peerId
			|| i->second.rich != rich) {
			break;
		}
		length += i->second.length;
		_requested.push_back(i->first);
		i = _itemsToRequest.erase(i);
		if (_requested.size() >= kRequestCountLimit
			|| length >= kRequestLengthLimit) {
			break;
		}
	}
	if (_requested.empty()) {
		return;
	}
	if (rich) {
		requestSomeRich(to, peerId);
		return;
	}
	const auto owner = &session->data();
	auto requests = std::vector<Ui::TranslateProviderRequest>();
	requests.reserve(_requested.size());
	auto ids = std::vector<FullMsgId>();
	ids.reserve(_requested.size());
	for (const auto &id : _requested) {
		if (const auto item = owner->message(id)) {
			requests.push_back(Ui::PrepareTranslateProviderRequest(
				_provider.get(),
				session->data().peer(id.peer),
				id.msg,
				item->originalText()));
			ids.push_back(id);
		}
	}
	_requested = std::move(ids);
	if (_requested.empty()) {
		requestSome();
		return;
	}
	_requestInProcess = true;
	const auto requestToken = ++_requestToken;
	_provider->requestBatch(
		std::move(requests),
		to,
		[=](int index, Ui::TranslateProviderResult result) {
			if (!_requestInProcess || (_requestToken != requestToken)) {
				return;
			}
			if (index < 0 || index >= _requested.size()) {
				return;
			}
			const auto &id = _requested[index];
			if (const auto item = owner->message(id)) {
				item->translationDone(
					to,
					result.text.value_or(TextWithEntities()));
			}
		},
		[=] {
			if (!_requestInProcess || (_requestToken != requestToken)) {
				return;
			}
			_requestInProcess = false;
			_requested.clear();
			requestSome();
		});
}

void TranslateTracker::requestSomeRich(LanguageId to, PeerId peerId) {
	const auto session = &_history->session();
	const auto owner = &session->data();
	const auto peer = owner->peerLoaded(peerId);
	if (!peer) {
		for (const auto &id : base::take(_requested)) {
			if (const auto item = owner->message(id)) {
				item->translationDone(to, TextWithEntities());
			}
		}
		requestSome();
		return;
	}
	auto mtpIds = QVector<MTPint>();
	mtpIds.reserve(_requested.size());
	auto ids = std::vector<FullMsgId>();
	ids.reserve(_requested.size());
	for (const auto &id : _requested) {
		const auto item = owner->message(id);
		if (item && item->richPage()) {
			mtpIds.push_back(MTP_int(id.msg));
			ids.push_back(id);
		}
	}
	_requested = std::move(ids);
	if (_requested.empty()) {
		requestSome();
		return;
	}
	_requestInProcess = true;
	const auto requestToken = ++_requestToken;
	const auto finish = [=] {
		_requestInProcess = false;
		_requested.clear();
		requestSome();
	};
	using Flag = MTPmessages_TranslateRichMessage::Flag;
	_api.request(MTPmessages_TranslateRichMessage(
		MTP_flags(Flag::f_peer | Flag::f_id),
		peer->input(),
		MTP_vector<MTPint>(mtpIds),
		MTPVector<MTPInputRichMessage>(),
		MTP_string(to.twoLetterCode()),
		MTPstring()
	)).done([=](const MTPmessages_TranslatedRichMessage &result) {
		if (!_requestInProcess || (_requestToken != requestToken)) {
			return;
		}
		const auto &list = result.data().vresult().v;
		for (auto i = 0, count = int(_requested.size()); i != count; ++i) {
			if (const auto item = owner->message(_requested[i])) {
				item->translationDone(to, (i < list.size())
					? Iv::ParseRichPage(session, list[i])
					: nullptr);
			}
		}
		finish();
	}).fail([=](const MTP::Error &) {
		if (!_requestInProcess || (_requestToken != requestToken)) {
			return;
		}
		for (const auto &id : _requested) {
			if (const auto item = owner->message(id)) {
				item->translationDone(to, TextWithEntities());
			}
		}
		finish();
	}).send();
}

void TranslateTracker::applyLimit() {
	const auto generationProjection = [](const auto &pair) {
		return pair.second.generation;
	};
	const auto owner = &_history->owner();

	// Erase starting with oldest generation till items count is not too big.
	while (_itemsForRecognize.size() > _limit) {
		const auto oldest = ranges::min_element(
			_itemsForRecognize,
			ranges::less(),
			generationProjection
		)->second.generation;
		for (auto i = begin(_itemsForRecognize)
			; i != end(_itemsForRecognize);) {
			if (i->second.generation == oldest) {
				if (const auto j = _itemsToRequest.find(i->first)
					; j != end(_itemsToRequest)) {
					if (const auto item = owner->message(i->first)) {
						item->translationShowRequiresRequest({});
					}
					_itemsToRequest.erase(j);
				}
				i = _itemsForRecognize.erase(i);
			} else {
				++i;
			}
		}
	}
}

void TranslateTracker::recognizeCollected() {
	for (auto &[id, entry] : _itemsForRecognize) {
		if (const auto text = std::get_if<QString>(&entry.id)) {
			entry.id = Platform::Language::Recognize(*text);
		}
	}
}

void TranslateTracker::trackSkipLanguages() {
	Core::App().settings().skipTranslationLanguagesValue(
	) | rpl::on_next([=](const std::vector<LanguageId> &skip) {
		if (_groupAutoTranslate) {
			_skipLanguages = skip;
			cancelToRequest();
			cancelSentRequest();
			_history->session().changes().historyUpdated(
				_history,
				Data::HistoryUpdate::Flag::TranslatedTo);
			return;
		}
		const auto wasOfferedFrom = _history->translateOfferedFrom();
		const auto wasTranslatedTo = _history->translatedTo();
		checkRecognized(skip);
		if (wasTranslatedTo
			&& wasOfferedFrom
			&& !_history->translateOfferedFrom()) {
			stopAndRevert();
		}
	}, _trackingLifetime);
}

void TranslateTracker::trackTranslationDisabled() {
	using PeerFlag = Data::PeerUpdate::Flag;
	_history->session().changes().peerFlagsValue(
		_history->peer,
		PeerFlag::TranslationDisabled
	) | rpl::skip(1) | rpl::on_next([=] {
		using TranslationFlag = PeerData::TranslationFlag;
		if (_history->peer->translationFlag() == TranslationFlag::Disabled
			&& _history->translatedTo()) {
			stopAndRevert();
		}
	}, _trackingLifetime);
}

void TranslateTracker::checkRecognized() {
	checkRecognized(Core::App().settings().skipTranslationLanguages());
}

void TranslateTracker::checkRecognized(const std::vector<LanguageId> &skip) {
	if (!_trackingLanguage) {
		_history->translateOfferFrom({});
		return;
	}
	auto languages = base::flat_map<LanguageId, int>();
	for (const auto &[id, entry] : _itemsForRecognize) {
		if (const auto id = std::get_if<LanguageId>(&entry.id)) {
			if (*id && !ranges::contains(skip, *id)) {
				++languages[*id];
			}
		}
	}
	using namespace base;
	const auto count = int(_itemsForRecognize.size());
	constexpr auto p = &flat_multi_map_pair_type<LanguageId, int>::second;
	const auto threshold = (count > kEnoughForRecognition)
		? (count * kEnoughForTranslation / kEnoughForRecognition)
		: _allLoaded
		? std::min(count, kEnoughForTranslation)
		: kEnoughForTranslation;
	const auto translatable = ranges::accumulate(
		languages,
		0,
		ranges::plus(),
		p);
	if (count < kEnoughForTranslation) {
		// Don't change offer by small amount of messages.
	} else if (translatable >= threshold) {
		_history->translateOfferFrom(
			ranges::max_element(languages, ranges::less(), p)->first);
	} else {
		_history->translateOfferFrom({});
	}
}

} // namespace HistoryView
