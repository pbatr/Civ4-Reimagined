#pragma once
#include "CvMessageData.h"

// The orders to sign or cancel a deal belong to the program of the game and not to the DLL. These do the same.

class SignDeal : public CvMessageData
{
public:
	SignDeal() : CvMessageData(GAMEMESSAGE_IMPLEMENT_OFFER) {}
	SignDeal(PlayerTypes from, PlayerTypes to, const CLinkList<TradeData>* fromList, const CLinkList<TradeData>* toList) : CvMessageData(GAMEMESSAGE_IMPLEMENT_OFFER), players{from, to}
	{
		add(0, fromList);
		add(1, toList);
	}
	void Debug(char*) override {}
	void Execute() override
	{
		CLinkList<TradeData> lists[2];
		for (int i = 0; i < 2; i++)
			for (const TradeData& item : items[i])
				lists[i].insertAtEnd(item);
		GC.getGame().implementDeal(players[0], players[1], &lists[0], &lists[1]);
	}
	void PutInBuffer(FDataStreamBase* stream) override
	{
		for (int i = 0; i < 2; i++)
		{
			stream->Write((int)players[i]);
			stream->Write((int)items[i].size());
			for (const TradeData& item : items[i])
			{
				stream->Write((int)item.m_eItemType);
				stream->Write(item.m_iData);
			}
		}
	}
	void SetFromBuffer(FDataStreamBase* stream) override
	{
		for (int i = 0; i < 2; i++)
		{
			int count = 0;
			stream->Read((int*)&players[i]);
			stream->Read(&count);
			for (int j = 0; j < count; j++)
			{
				int type = 0, data = 0;
				stream->Read(&type);
				stream->Read(&data);
				TradeData item;
				setTradeItem(&item, (TradeableItems)type, data);
				items[i].push_back(item);
			}
		}
	}

private:
	void add(int side, const CLinkList<TradeData>* list)
	{
		if (list)
			for (CLLNode<TradeData>* node = list->head(); node; node = list->next(node))
				items[side].push_back(node->m_data);
	}

	PlayerTypes players[2];
	std::vector<TradeData> items[2];
};

class CancelDeal : public CvMessageData
{
public:
	explicit CancelDeal(int deal = -1) : CvMessageData(GAMEMESSAGE_KILL_DEAL), id(deal) {}
	void Debug(char*) override {}
	void Execute() override
	{
		if (CvDeal* deal = GC.getGame().getDeal(id))
			deal->kill();
	}
	void PutInBuffer(FDataStreamBase* stream) override { stream->Write(id); }
	void SetFromBuffer(FDataStreamBase* stream) override { stream->Read(&id); }

private:
	int id;
};
