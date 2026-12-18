#pragma once

class HistoryItem;

namespace Ui {
class PopupMenu;
}

namespace Window {
class SessionController;
}

namespace Menu {

void AddWhisperTranscribeAction(
	not_null<Ui::PopupMenu*> menu,
	not_null<HistoryItem*> item,
	not_null<Window::SessionController*> controller);

}
