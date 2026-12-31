#include "engine/WholeGame.h"
#include "CvPopupReturn.h"
#include "CvTalkingHeadMessage.h"

// Popups, messages and offers that a player hasn't seen yet are stored in the saved game or sent to other computers.

template <class T> static void checkCopy(const T& original, T& loaded)
{
	MemoryStream first, second;
	original.write(first);
	first.Rewind();
	loaded.read(first);
	CHECK(first.AtEnd());
	loaded.write(second);
	CHECK(first.compare(second).empty());
}

TEST(popups_can_be_saved)
{
	CvPopupInfo popup(BUTTONPOPUP_PYTHON, 1, -2, 3, 4, true, false), loaded, copy;
	popup.setText(L"Text with \x00e4\x00f6\x00fc");
	popup.setOnClickedPythonCallback("clicked");
	popup.setOnFocusPythonCallback("focused");
	popup.setPythonModule("Module");
	popup.addPythonButton(L"Yes", "yes.dds");
	popup.addPythonButton(L"No", "no.dds");
	checkCopy(popup, loaded);
	copy = loaded;
	CHECK_EQUAL((int)BUTTONPOPUP_PYTHON, (int)copy.getButtonPopupType());
	CHECK_EQUAL(-2, copy.getData2());
	CHECK(copy.getOption1() && !copy.getOption2());
	CHECK(copy.getText() == popup.getText());
	CHECK_EQUAL(2, copy.getNumPythonButtons());
	CHECK(copy.getPythonButtonText(1) == L"No");
	CHECK(copy.getPythonButtonArt(0) == "yes.dds");
	CHECK(copy.getPythonModule() == "Module");
}

TEST(messages_can_be_saved)
{
	CvTalkingHeadMessage message(12, 10, L"A city was founded", "AS2D_TEST", MESSAGE_TYPE_MAJOR_EVENT, "icon.dds", (ColorTypes)3, 5, 6, true, false), loaded;
	message.setFromPlayer((PlayerTypes)2);
	message.setTarget(CHATTARGET_TEAM);
	checkCopy(message, loaded);
	CHECK_EQUAL(12, loaded.getTurn());
	CHECK_EQUAL(5, loaded.getX());
	CHECK_EQUAL(6, loaded.getY());
	CHECK(loaded.getOffScreenArrows() && !loaded.getOnScreenArrows());
	CHECK_EQUAL((int)MESSAGE_TYPE_MAJOR_EVENT, (int)loaded.getMessageType());
}

TEST(offers_can_be_sent)
{
	CvDiploParameters offer((PlayerTypes)1), loaded(NO_PLAYER);
	CLinkList<TradeData> ours, theirs;
	TradeData item;
	setTradeItem(&item, TRADE_GOLD, 50);
	ours.insertAtEnd(item);
	setTradeItem(&item, TRADE_TECHNOLOGIES, 7);
	theirs.insertAtEnd(item);
	setTradeItem(&item, TRADE_OPEN_BORDERS);
	theirs.insertAtEnd(item);
	offer.setOurOfferList(ours);
	offer.setTheirOfferList(theirs);
	offer.setDiploComment((DiploCommentTypes)2, CvWString("Berlin"), 7, CvWString("Paris"));
	offer.setAIContact(true);
	offer.setTheirOffering(true);
	offer.setChatText(L"Hello");
	checkCopy(offer, loaded);
	CHECK_EQUAL(1, (int)loaded.getWhoTalkingTo());
	CHECK_EQUAL(1, loaded.getOurOfferList().getLength());
	CHECK_EQUAL(2, loaded.getTheirOfferList().getLength());
	CHECK_EQUAL(50, loaded.getOurOfferList().head()->m_data.m_iData);
	CHECK_EQUAL((size_t)3, loaded.getDiploCommentArgs().size());
	CHECK(loaded.getAIContact() && loaded.getTheirOffering() && !loaded.getOurOffering() && !loaded.getRenegotiate());
}

TEST(answers_of_popups_can_be_sent)
{
	PopupReturn answer, loaded;
	answer.setSelectedRadioButton(2);
	answer.setSelectedRadioButton(1, 2);
	answer.setCheckboxBitfield(5);
	answer.setEditBoxString(L"Neu-K\x00f6ln");
	answer.setSpinnerWidgetValue(9);
	answer.setSelectedPulldownValue(4);
	answer.setSelectedListBoxValue(3);
	answer.setCurrentSpinBoxValue(8);
	answer.setButtonClicked(6);
	MemoryStream first, second;
	answer.write(&first);
	first.Rewind();
	loaded.read(&first);
	CHECK(first.AtEnd());
	loaded.write(&second);
	CHECK(first.compare(second).empty());
	const PopupReturn copy(loaded);
	CHECK_EQUAL(1, copy.getSelectedRadioButton(2));
	CHECK_EQUAL(6, copy.getButtonClicked());
	CHECK(std::wstring(copy.getEditBoxString()) == L"Neu-K\x00f6ln");
}
