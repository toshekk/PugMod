#include "precompiled.h"

CPugPause gPugPause;

void CPugPause::ServerActivate()
{
	m_TacUsed[TERRORIST] = m_TacUsed[CT] = 0;
	m_Type = m_Duration = 0;
	this->m_State = PUG_PAUSE_NONE;

	this->m_BuyTime = 0.0f;

	this->m_Team = UNASSIGNED;
}

void CPugPause::ResetMatch()
{
    m_TacUsed[TERRORIST] = m_TacUsed[CT] = 0;
    m_State = PUG_PAUSE_NONE;
    m_Type = m_Duration = 0;
    gPugTask.Remove(E_TASK::PAUSE_MATCH);
}

void CPugPause::SwapTeams()
{
    std::swap(m_TacUsed[TERRORIST], m_TacUsed[CT]);
    m_State = PUG_PAUSE_NONE;
    m_Type = m_Duration = 0;
    gPugTask.Remove(E_TASK::PAUSE_MATCH);
}

void CPugPause::Request(CBasePlayer* Player, bool Tactical)
{
    auto Team = Player->m_iTeam;
    auto State = gPugMod.GetState();
    if ((Team != CT && Team != TERRORIST) || !g_pGameRules || CSGameRules()->m_bCompleteReset ||
        (State != STATE_FIRST_HALF && State != STATE_SECOND_HALF && State != STATE_OVERTIME)) {
        gPugUtil.PrintColor(Player->edict(), E_PRINT_TEAM::DEFAULT, "^4[%s]^1 Timeouts are available only during live play.", gPugCvar.m_Tag->string);
        return;
    }
    if (m_State != PUG_PAUSE_NONE) {
        gPugUtil.PrintColor(Player->edict(), E_PRINT_TEAM::DEFAULT, "^4[%s]^1 A timeout is already pending or active.", gPugCvar.m_Tag->string);
        return;
    }
    if (Tactical && m_TacUsed[Team] >= 4) {
        gPugUtil.PrintColor(Player->edict(), E_PRINT_TEAM::DEFAULT, "^4[%s]^1 No tactical timeouts remaining.", gPugCvar.m_Tag->string);
        return;
    }
    m_Type = Tactical ? 1 : 2;
    m_Duration = Tactical ? 30 : 0;
    m_Team = Team;
    m_State = PUG_PAUSE_PAUSE;
    if (CSGameRules()->m_bFreezePeriod) {
        RestartRound();
        return;
    }
    if (Tactical)
        gPugUtil.PrintColor(nullptr, E_PRINT_TEAM::DEFAULT, "^4[%s]^1 %s requested a tactical timeout for the next round (%d/4 used when started).", gPugCvar.m_Tag->string, g_Pug_TeamName[Team], m_TacUsed[Team] + 1);
    else
        gPugUtil.PrintColor(nullptr, E_PRINT_TEAM::DEFAULT, "^4[%s]^1 %s requested a technical timeout for the next round.", gPugCvar.m_Tag->string, g_Pug_TeamName[Team]);
}

void CPugPause::Init(CBasePlayer* Player)
{
	if (m_State != PUG_PAUSE_NONE) return;
	m_Type = m_Duration = 0;
	if (gPugAdmin.CheckAccess(Player, ADMIN_LEVEL_B))
	{
		if (gPugCvar.m_PauseTimeout->value > 0.0f)
		{
			auto State = gPugMod.GetState();

			if (State == STATE_FIRST_HALF || State == STATE_SECOND_HALF || State == STATE_OVERTIME)
			{
				this->m_State = PUG_PAUSE_PAUSE;

				this->m_Team = UNASSIGNED;

				gPugUtil.PrintColor(nullptr, Player->entindex(), _T("^4[%s]^1 ^3%s^1 paused match: Game will pause on next round start."), gPugCvar.m_Tag->string, STRING(Player->edict()->v.netname));
			}
			else
			{
				gPugUtil.PrintColor(Player->edict(), E_PRINT_TEAM::DEFAULT, _T("^4[%s]^1 Unable to pause match while game is not running."), gPugCvar.m_Tag->string);
			}
		}
		else
		{
			gPugUtil.PrintColor(Player->edict(), E_PRINT_TEAM::DEFAULT, _T("^4[%s]^1 Pause timeout is not set."), gPugCvar.m_Tag->string);
		}
	}
}

void CPugPause::Init(TeamName Team)
{
	if (m_State != PUG_PAUSE_NONE) return;
	m_Type = m_Duration = 0;
	if (Team == TERRORIST || Team == CT)
	{
		if (gPugCvar.m_PauseTimeout->value > 0.0f)
		{
			auto State = gPugMod.GetState();

			if (State == STATE_FIRST_HALF || State == STATE_SECOND_HALF || State == STATE_OVERTIME)
			{
				this->m_State = PUG_PAUSE_PAUSE;

				this->m_Team = Team;

				gPugUtil.PrintColor(nullptr, (Team == TERRORIST ? E_PRINT_TEAM::RED : E_PRINT_TEAM::BLUE), _T("^4[%s]^1 The ^3%s^1 team paused match: Game will pause on next round start."), gPugCvar.m_Tag->string, g_Pug_TeamName[Team]);
			}
		}
	}
}

void CPugPause::RestartRound()
{
	auto State = gPugMod.GetState();

	if (State == STATE_FIRST_HALF || State == STATE_SECOND_HALF || State == STATE_OVERTIME)
	{
		if (this->m_State == PUG_PAUSE_PAUSE)
		{
			this->m_State = PUG_PAUSE_PAUSED;

			this->m_BuyTime = gPugCvar.m_MpBuyTime->value;

            const int PauseTime = m_Type == 2 ? 60 : (m_Type == 1 ? 30 : static_cast<int>(gPugCvar.m_PauseTimeout->value));
            if (m_Type == 1) ++m_TacUsed[m_Team];
            g_engfuncs.pfnCvar_DirectSet(gPugCvar.m_MpBuyTime, std::to_string(PauseTime / 60.0f).c_str());
            SetRoundTime(PauseTime + 1, true);
            gPugTask.Create(E_TASK::PAUSE_MATCH, 0.5f, true, PauseTime);
            if (m_Type == 2)
                gPugUtil.PrintColor(nullptr, E_PRINT_TEAM::DEFAULT, "^4[%s]^1 Technical timeout. Waiting for admin to resume (.unpause).", gPugCvar.m_Tag->string);
            else if (m_Type == 1)
                gPugUtil.PrintColor(nullptr, E_PRINT_TEAM::DEFAULT, "^4[%s]^1 %s tactical timeout: 30 seconds (%d/4 used).", gPugCvar.m_Tag->string, g_Pug_TeamName[m_Team], m_TacUsed[m_Team]);
            else
                gPugUtil.PrintColor(nullptr, E_PRINT_TEAM::DEFAULT, "^4[%s]^1 Match paused for %d seconds.", gPugCvar.m_Tag->string, PauseTime);
		}
	}
	else
	{
		this->m_State = PUG_PAUSE_NONE;

		this->m_BuyTime = 0.0f;

		this->m_Team = UNASSIGNED;
	}
}

void CPugPause::Unpause(CBasePlayer* Player)
{
    if (!gPugAdmin.CheckAccess(Player, ADMIN_LEVEL_B)) return;
    if (m_State != PUG_PAUSE_PAUSED) {
        gPugUtil.PrintColor(Player->edict(), E_PRINT_TEAM::DEFAULT, "^4[%s]^1 No active timeout.", gPugCvar.m_Tag->string);
        return;
    }
    gPugUtil.PrintColor(nullptr, E_PRINT_TEAM::DEFAULT, "^4[%s]^1 Match resumed by %s.", gPugCvar.m_Tag->string, STRING(Player->edict()->v.netname));
    Resume();
}

void CPugPause::Timer(int PauseTime)
{
    auto State = gPugMod.GetState();
    if (m_State != PUG_PAUSE_PAUSED || !g_pGameRules || (State != STATE_FIRST_HALF && State != STATE_SECOND_HALF && State != STATE_OVERTIME)) {
        gPugTask.Remove(E_TASK::PAUSE_MATCH);
        return;
    }
    if (m_Type == 2) {
        // Refresh the freeze window before it expires; only Unpause ends it.
        if (gpGlobals->time - CSGameRules()->m_fRoundStartTime >= 30.0f)
            SetRoundTime(60, true);
        gPugUtil.SendHud(nullptr, g_Pause_HudParam1, "TECHNICAL TIMEOUT\nWAITING FOR ADMIN (.unpause)");
        return;
    }
    int RemainTime = PauseTime - static_cast<int>(gpGlobals->time - CSGameRules()->m_fRoundStartTime);
    if (RemainTime <= 0) { Resume(); return; }
    char Text[128];
    snprintf(Text, sizeof(Text), "%s %02d:%02d\nWAITING TO CONTINUE", m_Type == 1 ? "TACTICAL TIMEOUT" : "MATCH PAUSED", RemainTime / 60, RemainTime % 60);
    gPugUtil.SendHud(nullptr, g_Pause_HudParam1, Text);
}

void CPugPause::Resume()
{
    m_State = PUG_PAUSE_NONE;
    m_Type = m_Duration = 0;
    m_Team = UNASSIGNED;
    gPugTask.Remove(E_TASK::PAUSE_MATCH);
    g_engfuncs.pfnCvar_DirectSet(gPugCvar.m_MpBuyTime, std::to_string(m_BuyTime).c_str());
    SetRoundTime(static_cast<int>(gPugCvar.m_MpFreezeTime->value), true);
    for (int i = 1; i <= gpGlobals->maxClients; ++i) {
        auto Entity = INDEXENT(i);
        if (!gPugUtil.IsNetClient(Entity)) continue;
        if (gPugCvar.m_SoundEnable->value != 0.0f)
            gPugUtil.ClientCommand(Entity, "spk \"barney/letsgo\"");
        gPugUtil.SendHud(Entity, g_Pause_HudParam2, "MATCH WILL CONTINUE AFTER FREEZETIME");
        gPugUtil.PrintColor(Entity, E_PRINT_TEAM::DEFAULT, "^4[%s]^1 Match will continue after freezetime.", gPugCvar.m_Tag->string);
    }
}

void CPugPause::SetRoundTime(int Time, bool FreezePeriod)
{
	if (g_pGameRules)
	{
		if (!CSGameRules()->m_bCompleteReset)
		{
			CSGameRules()->m_bFreezePeriod = FreezePeriod;

			CSGameRules()->m_iRoundTimeSecs = Time;

			CSGameRules()->m_iIntroRoundTime = Time;

			CSGameRules()->m_fRoundStartTime = gpGlobals->time;
		}
	}

	static int iMsgRoundTime;

	if (iMsgRoundTime || (iMsgRoundTime = GET_USER_MSG_ID(PLID, "RoundTime", NULL)))
	{
		MESSAGE_BEGIN(MSG_ALL, iMsgRoundTime);
		WRITE_SHORT(Time);
		MESSAGE_END();
	}
}