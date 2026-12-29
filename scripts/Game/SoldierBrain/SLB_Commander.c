enum SLB_EObjective
{
	DEFEND,	//!< Hold the area around this entity
	SEIZE	//!< Take the area around this entity
}

[EntityEditorProps(category: "Soldier Brain", description: "Optional high command. Place one per faction, at the objective. Squads then share contacts by radio and support each other.", color: "0 0 255 255")]
class SLB_CommanderClass : GenericEntityClass
{
}

//! High command of one faction. Knows only what squad leaders report by radio, and everything takes time.
class SLB_Commander : GenericEntity
{
	[Attribute("1", UIWidgets.CheckBox, "Turn the high command on or off. Off means every group fights on its own.", category: "High command")]
	protected bool m_bEnabled;

	[Attribute("US", UIWidgets.EditBox, "Key of the faction which is commanded, such as US or USSR", category: "High command")]
	protected string m_sFaction;

	[Attribute("0", UIWidgets.ComboBox, "Overall objective, at the position of this entity", "", ParamEnumArray.FromEnum(SLB_EObjective), category: "High command")]
	protected SLB_EObjective m_eObjective;

	[Attribute("150", UIWidgets.EditBox, "Size of the objective [m]", category: "High command")]
	protected float m_fObjectiveRadius;

	[Attribute("0", UIWidgets.EditBox, "Only groups which start within this distance are commanded, 0 means all groups of the faction [m]", category: "High command")]
	protected float m_fCommandRadius;

	[Attribute("6", UIWidgets.EditBox, "Average time a squad leader needs to send a contact report [s]", category: "Radio")]
	protected float m_fReportDelay;

	[Attribute("4", UIWidgets.EditBox, "Average time until other squads have passed a report on to their soldiers [s]", category: "Radio")]
	protected float m_fRelayDelay;

	[Attribute("20", UIWidgets.EditBox, "How wrong reported coordinates can be [m]", category: "Radio")]
	protected float m_fReportError;

	[Attribute("3000", UIWidgets.EditBox, "Radio range between two squads [m]", category: "Radio")]
	protected float m_fRadioRange;

	[Attribute("45", UIWidgets.EditBox, "A squad which was in contact and does not answer for this long is assumed lost, and its last position is searched [s]", category: "Radio")]
	protected float m_fRadioCheckTime;

	[Attribute("10", UIWidgets.EditBox, "Time the commander thinks about a new contact [s]", category: "Decisions")]
	protected float m_fDecisionDelay;

	[Attribute("1.5", UIWidgets.EditBox, "Own soldiers per reported enemy the commander wants in a fight", "0.5 5 0.1", category: "Decisions")]
	protected float m_fForceRatio;

	[Attribute("800", UIWidgets.EditBox, "Patrols are not sent further than this to support others [m]", category: "Decisions")]
	protected float m_fSupportDistance;

	[Attribute("1", UIWidgets.CheckBox, "Outnumbered patrols may withdraw to the garrison or to another patrol", category: "Falling back")]
	protected bool m_bAllowFallBack;

	[Attribute("1.5", UIWidgets.EditBox, "A patrol is outnumbered when there are this many enemies per own soldier", "1 5 0.1", category: "Falling back")]
	protected float m_fOutnumberedRatio;

	[Attribute("600", UIWidgets.EditBox, "Nobody falls back further than this [m]", category: "Falling back")]
	protected float m_fFallBackDistance;

	[Attribute("150", UIWidgets.EditBox, "Friends who are closer than this come to help instead of calling the patrol back [m]", category: "Falling back")]
	protected float m_fHelpDistance;

	[Attribute("30", UIWidgets.EditBox, "Time between the position reports of a squad [s]", category: "Radio")]
	protected float m_fPositionReportInterval;

	[Attribute("1", UIWidgets.CheckBox, "Defenders may be sent on counter-attacks and clearance patrols", category: "Decisions")]
	protected bool m_bAllowCounterAttack;

	[Attribute("300", UIWidgets.EditBox, "Defenders are not sent further than this from the objective [m]", category: "Decisions")]
	protected float m_fCounterAttackDistance;

	[Attribute("1", UIWidgets.EditBox, "Number of defending groups which always stay", category: "Decisions")]
	protected int m_iMinDefenders;

	[Attribute("120", UIWidgets.EditBox, "Time between the alarm and the departure of the reserve [s]", category: "Reserve")]
	protected float m_fReserveDelay;

	[Attribute("0", UIWidgets.CheckBox, "Every reserve leaves when the delay is over, even when the others could win alone. Otherwise only as many as are needed.", category: "Reserve")]
	protected bool m_bSendWholeReserve;

	[Attribute("250", UIWidgets.EditBox, "A reserve in vehicles gets out this far from the enemy [m]", category: "Reserve")]
	protected float m_fDismountDistance;

	[Attribute("600", UIWidgets.EditBox, "Defenders relax when nothing was reported for this long [s]", category: "Decisions")]
	protected float m_fStandDownTime;

	[Attribute("0", UIWidgets.CheckBox, "Write reports and orders to the console log", category: "Debug")]
	protected bool m_bDebugLog;

	protected ref array<ref SLB_CommandedGroup> m_aGroups = {};
	protected ref array<ref SLB_KnownEnemy> m_aEnemies = {};
	protected ref array<ref SLB_RadioMessage> m_aReports = {};
	protected ref array<ref SLB_RadioMessage> m_aRelays = {};
	protected ref array<vector> m_aSilentPositions = {};
	protected ref array<float> m_aSilentTimes = {};
	protected float m_fNextGroupSearch_ms;
	protected float m_fNextDecision_ms;
	protected float m_fAlarm_ms = -1;
	protected float m_fLastReport_ms;
	protected ref ScriptInvokerVoid m_OnAlarm;

	protected static ref array<SLB_Commander> s_aCommanders = {};

	protected static const int UPDATE_INTERVAL_MS = 1000;
	protected static const float GROUP_SEARCH_INTERVAL_MS = 5000;
	protected static const float DECISION_INTERVAL_MS = 4000;
	protected static const float REPORT_REPEAT_MS = 25000;
	protected static const float REPORT_MOVED_DISTANCE = 30;
	protected static const float REPORT_RETRY_MS = 15000;
	protected static const float ENEMY_FORGOTTEN_S = 240;
	protected static const float ENEMY_LOST_S = 45;
	protected static const float NEAR_ENEMY_DISTANCE = 250;
	protected static const float STALLED_FIGHT_MS = 45000;
	protected static const float NEW_COORDINATES_DISTANCE = 45;
	protected static const float MAP_GRID = 10;
	protected static const float HOLD_REVIEW_MS = 20000;
	protected static const float HEAVY_FIRE = 0.85;
	protected static const int HOLD_REVIEWS_MAX = 2;

	//------------------------------------------------------------------------------------------------
	void SLB_Commander(IEntitySource src, IEntity parent)
	{
		SetEventMask(EntityEvent.INIT);
	}

	//------------------------------------------------------------------------------------------------
	void ~SLB_Commander()
	{
		if (s_aCommanders)
			s_aCommanders.RemoveItem(this);

		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(UpdateCommand);
	}

	//------------------------------------------------------------------------------------------------
	override protected void EOnInit(IEntity owner)
	{
		if (!GetGame().InPlayMode() || !Replication.IsServer())
			return;

		s_aCommanders.Insert(this);
		GetGame().GetCallqueue().CallLater(UpdateCommand, UPDATE_INTERVAL_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	//! For mission scripts. Null when this faction has no high command.
	static SLB_Commander GetCommander(string factionKey)
	{
		foreach (SLB_Commander commander : s_aCommanders)
		{
			if (commander && commander.m_sFaction == factionKey)
				return commander;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	bool IsEnabled()
	{
		return m_bEnabled;
	}

	//------------------------------------------------------------------------------------------------
	//! No contact, but something is wrong: somebody found a dead friend
	void ReportSuspicion(vector position)
	{
		if (!m_bEnabled)
			return;

		Log(string.Format("a body was found at %1", position));
		AddEnemy(ToCoordinates(position), 1, false, null, SLB_Utils.GetTime());
	}

	//------------------------------------------------------------------------------------------------
	//! Turning it off gives every group its own waypoints back
	void SetEnabled(bool enabled)
	{
		if (m_bEnabled == enabled)
			return;

		m_bEnabled = enabled;
		if (enabled)
			return;

		foreach (SLB_CommandedGroup group : m_aGroups)
		{
			if (group.IsAlive() && group.m_eOrder != SLB_EOrder.NONE)
				group.Resume();
		}

		m_aGroups.Clear();
		m_aReports.Clear();
		m_aRelays.Clear();
		m_aEnemies.Clear();
		m_fAlarm_ms = -1;
	}

	//------------------------------------------------------------------------------------------------
	bool IsAlarmRaised()
	{
		return m_fAlarm_ms >= 0;
	}

	//------------------------------------------------------------------------------------------------
	//! Called when the first enemy has been reported
	ScriptInvokerVoid GetOnAlarm()
	{
		if (!m_OnAlarm)
			m_OnAlarm = new ScriptInvokerVoid();

		return m_OnAlarm;
	}

	//------------------------------------------------------------------------------------------------
	void SetDebugLog(bool debugLog)
	{
		m_bDebugLog = debugLog;
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateCommand()
	{
		if (!m_bEnabled)
			return;

		float time = SLB_Utils.GetTime();
		if (time > m_fNextGroupSearch_ms)
		{
			m_fNextGroupSearch_ms = time + GROUP_SEARCH_INTERVAL_MS;
			FindGroups();
		}

		CheckGroups(time);
		foreach (SLB_CommandedGroup group : m_aGroups)
		{
			PrepareReport(group, time);
			ReportPosition(group, time);
		}

		ReceiveReports(time);
		PassReportsOn(time);
		ForgetEnemies();
		UpdateOrders(time);

		if (time > m_fNextDecision_ms)
		{
			m_fNextDecision_ms = time + DECISION_INTERVAL_MS;
			Decide(time);
		}
	}

	//------------------------------------------------------------------------------------------------
	// Groups

	//------------------------------------------------------------------------------------------------
	protected void FindGroups()
	{
		if (!GetGame().GetAIWorld())
			return;

		array<AIAgent> agents = {};
		GetGame().GetAIWorld().GetAIAgents(agents);
		foreach (AIAgent agent : agents)
		{
			SCR_AIGroup group = SCR_AIGroup.Cast(agent);
			if (!group || group.IsSlave() || group.GetAgentsCount() == 0 || group.GetPlayerCount() > 0 || !group.GetFaction() || group.GetFaction().GetFactionKey() != m_sFaction)
				continue;

			// Its men get their new heads one after the other
			if (!group.FindComponent(SLB_BrainComponent) || group.SLB_GetSquad().GetSoldiers().IsEmpty() || IsCommanded(group))
				continue;

			if (m_fCommandRadius > 0 && vector.DistanceXZ(group.GetOrigin(), GetOrigin()) > m_fCommandRadius)
				continue;

			SLB_CommandedGroup commanded = new SLB_CommandedGroup(group);
			m_aGroups.Insert(commanded);
			Log(string.Format("%1 (%2 men) reports in, task %3", commanded.m_sName, group.GetAgentsCount(), typename.EnumToString(SLB_ETask, commanded.m_eTask)));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsCommanded(notnull SCR_AIGroup group)
	{
		foreach (SLB_CommandedGroup commanded : m_aGroups)
		{
			if (commanded.m_Group == group)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! A squad which is wiped out cannot report it, but its silence is noticed
	protected void CheckGroups(float time)
	{
		for (int i = m_aGroups.Count() - 1; i >= 0; i--)
		{
			SLB_CommandedGroup group = m_aGroups[i];
			if (group.IsAlive())
			{
				group.m_vLastPosition = group.GetPosition();
				group.m_bWasInContact = group.IsInContact();
				continue;
			}

			if (group.m_bWasInContact)
			{
				m_aSilentPositions.Insert(group.m_vLastPosition);
				m_aSilentTimes.Insert(time + m_fRadioCheckTime * 1000);
			}

			foreach (SLB_RadioMessage report : m_aReports)
			{
				if (report.m_Group == group)
					report.m_Group = null;
			}

			for (int j = m_aRelays.Count() - 1; j >= 0; j--)
			{
				if (m_aRelays[j].m_Group == group)
					m_aRelays.Remove(j);
			}

			m_aGroups.Remove(i);
		}

		for (int i = m_aSilentTimes.Count() - 1; i >= 0; i--)
		{
			if (time < m_aSilentTimes[i])
				continue;

			Log(string.Format("a squad does not answer any more, last position %1", m_aSilentPositions[i]));
			AddEnemy(m_aSilentPositions[i], 1, false, null, time);
			m_aSilentTimes.Remove(i);
			m_aSilentPositions.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	// Radio

	//------------------------------------------------------------------------------------------------
	protected void PrepareReport(notnull SLB_CommandedGroup group, float time)
	{
		if (!group.IsAlive() || group.m_bReportPending)
			return;

		vector position;
		int strength;
		bool seen;
		if (!group.GetOwnContact(position, strength, seen))
			return;

		bool news = strength > group.m_iLastReported || (seen && !group.m_bLastSeen) || vector.DistanceXZ(position, group.m_vLastReported) > REPORT_MOVED_DISTANCE;
		if (time < group.m_fNextReport_ms && !(news && time > group.m_fNextReport_ms - 0.6 * REPORT_REPEAT_MS))
			return;

		// Nobody talks well on the radio while bullets hit the ground around him
		float delay = m_fReportDelay * Math.RandomFloat(0.6, 1.4);
		foreach (SLB_Brain soldier : group.GetBrain().GetSoldiers())
		{
			if (soldier.GetEntity() == group.m_Group.GetLeaderEntity())
				delay *= 1 + soldier.GetKnowledge().m_fSuppression;
		}

		SLB_RadioMessage report = new SLB_RadioMessage();
		report.m_Group = group;
		report.m_Radioman = group.m_Group.GetLeaderEntity();
		report.m_vPosition = ToCoordinates(position);
		report.m_iStrength = strength;
		report.m_bSeen = seen;
		report.m_fArrival_ms = time + delay * 1000;
		m_aReports.Insert(report);
		group.m_bReportPending = true;
	}

	//------------------------------------------------------------------------------------------------
	//! Everybody knows roughly where the other squads are, and no better than their last report
	protected void ReportPosition(notnull SLB_CommandedGroup group, float time)
	{
		if (!group.IsAlive() || time < group.m_fNextPositionReport_ms)
			return;

		group.m_fNextPositionReport_ms = time + m_fPositionReportInterval * Math.RandomFloat(800, 1200);
		vector position = ToCoordinates(group.GetPosition());
		if (vector.DistanceXZ(position, group.m_vKnownPosition) < REPORT_MOVED_DISTANCE)
			return;

		group.m_vKnownPosition = position;
		Log(string.Format("%1 reports own position %2", group.m_sName, position));
	}

	//------------------------------------------------------------------------------------------------
	//! Coordinates are read from a map, in a hurry
	protected vector ToCoordinates(vector position)
	{
		position[0] = Math.Round((position[0] + Math.RandomFloat(-m_fReportError, m_fReportError)) / MAP_GRID) * MAP_GRID;
		position[2] = Math.Round((position[2] + Math.RandomFloat(-m_fReportError, m_fReportError)) / MAP_GRID) * MAP_GRID;
		return SLB_Utils.SnapToGround(position);
	}

	//------------------------------------------------------------------------------------------------
	protected void ReceiveReports(float time)
	{
		for (int i = m_aReports.Count() - 1; i >= 0; i--)
		{
			SLB_RadioMessage report = m_aReports[i];
			if (time < report.m_fArrival_ms)
				continue;

			SLB_CommandedGroup sender = report.m_Group;
			if (sender)
				sender.m_bReportPending = false;

			// The squad leader was hit while he was talking, somebody else has to take the radio
			if (!sender || !SLB_Utils.IsAlive(report.m_Radioman))
			{
				if (sender)
					sender.m_fNextReport_ms = time + REPORT_RETRY_MS;

				Log("a contact report breaks off");
				m_aReports.Remove(i);
				continue;
			}

			sender.m_fNextReport_ms = time + REPORT_REPEAT_MS;
			sender.m_vLastReported = report.m_vPosition;
			sender.m_iLastReported = report.m_iStrength;
			sender.m_bLastSeen = report.m_bSeen;
			Log(string.Format("%1 reports %2 enemies at %3, seen %4", sender.m_sName, report.m_iStrength, report.m_vPosition, report.m_bSeen));
			AddEnemy(report.m_vPosition, report.m_iStrength, report.m_bSeen, sender, time);
			m_aReports.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Everybody on the net hears the report
	protected void AddEnemy(vector position, int strength, bool seen, SLB_CommandedGroup sender, float time)
	{
		m_fLastReport_ms = time;
		SLB_KnownEnemy enemy;
		float mergeDistance = SLB_KnownEnemy.MERGE_DISTANCE;
		if (!seen)
			mergeDistance = SLB_KnownEnemy.MERGE_DISTANCE_HEARD;

		foreach (SLB_KnownEnemy known : m_aEnemies)
		{
			float distance = vector.DistanceXZ(known.m_vPosition, position);
			if (distance < mergeDistance && (!enemy || distance < vector.DistanceXZ(enemy.m_vPosition, position)))
				enemy = known;
		}

		if (!enemy)
		{
			enemy = new SLB_KnownEnemy(position);
			m_aEnemies.Insert(enemy);
		}

		enemy.Update(position, strength, seen);
		vector origin = position;
		if (sender)
			origin = sender.GetPosition();

		foreach (SLB_CommandedGroup group : m_aGroups)
		{
			if (group == sender || !group.IsAlive() || vector.DistanceXZ(group.GetPosition(), origin) > m_fRadioRange)
				continue;

			SLB_RadioMessage relay = new SLB_RadioMessage();
			relay.m_Group = group;
			relay.m_From = sender;
			relay.m_vPosition = position;
			relay.m_iStrength = strength;
			relay.m_bSeen = seen;
			relay.m_fArrival_ms = time + m_fRelayDelay * Math.RandomFloat(500, 1500);
			m_aRelays.Insert(relay);
		}

		if (m_fAlarm_ms >= 0)
			return;

		m_fAlarm_ms = time;
		Log("alarm");
		if (m_OnAlarm)
			m_OnAlarm.Invoke();
	}

	//------------------------------------------------------------------------------------------------
	//! Squad leaders tell their soldiers where to look
	protected void PassReportsOn(float time)
	{
		for (int i = m_aRelays.Count() - 1; i >= 0; i--)
		{
			SLB_RadioMessage relay = m_aRelays[i];
			if (time < relay.m_fArrival_ms)
				continue;

			SLB_CommandedGroup group = relay.m_Group;
			m_aRelays.Remove(i);
			if (!group || !group.IsAlive())
				continue;

			group.GetBrain().OnRadio(relay.m_vPosition);

			// Somebody close by is fighting them: a patrol or the reserve does not walk past that
			if (relay.m_From && relay.m_From.IsAlive() && group.m_eOrder != SLB_EOrder.FALL_BACK && group.GetBrain().JoinFight(relay.m_From.GetBrain()))
				Log(string.Format("%1 joins the fight of %2", group.m_sName, relay.m_From.m_sName));

			if (group.m_eTask == SLB_ETask.DEFEND && group.m_eOrder == SLB_EOrder.NONE)
			{
				Log(group.m_sName + " stands to");
				group.StandTo();
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void ForgetEnemies()
	{
		for (int i = m_aEnemies.Count() - 1; i >= 0; i--)
		{
			if (m_aEnemies[i].GetAge() < ENEMY_FORGOTTEN_S)
				continue;

			foreach (SLB_CommandedGroup group : m_aGroups)
			{
				if (group.m_Target == m_aEnemies[i])
					group.m_Target = null;
			}

			m_aEnemies.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	// Orders

	//------------------------------------------------------------------------------------------------
	protected void UpdateOrders(float time)
	{
		foreach (SLB_CommandedGroup group : m_aGroups)
		{
			if (!group.IsAlive())
				continue;

			// Defenders who meet the enemy themselves do not wait for the radio
			if (group.m_eTask == SLB_ETask.DEFEND && group.m_eOrder == SLB_EOrder.NONE && group.IsInContact())
			{
				Log(group.m_sName + " is in contact and stands to");
				group.StandTo();
				continue;
			}

			group.UpdateBoarding();
			group.UpdateDrive(m_fDismountDistance);
			switch (group.m_eOrder)
			{
				case SLB_EOrder.STAND_TO:
				{
					if (m_aEnemies.IsEmpty() && !group.IsInContact() && time - m_fLastReport_ms > m_fStandDownTime * 1000)
					{
						Log(group.m_sName + " stands down");
						group.Resume();
					}
					break;
				}

				case SLB_EOrder.HOLD:
				{
					if (!group.IsEngaged() || !group.m_Target)
						group.Resume();
					break;
				}

				case SLB_EOrder.RETURN:
				{
					if (group.m_eTask == SLB_ETask.DEFEND && !group.IsAtHome() && !group.IsOrderCompleted())
						break;

					group.Resume();
					if (group.m_eTask == SLB_ETask.DEFEND && !m_aEnemies.IsEmpty())
						group.StandTo();
					break;
				}

				case SLB_EOrder.FALL_BACK:
				{
					if (group.IsAtFriend())
					{
						Log(string.Format("%1 has reached %2", group.m_sName, group.m_Friend.m_sName));
						group.Rally();
					}
					else if (!group.m_Friend || !group.m_Friend.IsAlive())
					{
						group.Resume();
					}
					else
					{
						group.UpdateFallBack();
					}
					break;
				}

				case SLB_EOrder.SUPPORT:
				{
					if (!group.m_Target)
						OnAreaClear(group);
					else if (!group.m_Friend || !group.m_Friend.IsAlive() || group.IsAtFriend() || group.IsOrderCompleted())
						GiveAttackOrder(group, SLB_EOrder.FLANK_ATTACK, group.m_Target);
					break;
				}

				case SLB_EOrder.NONE:
					break;

				default:
				{
					if (group.IsOrderCompleted())
						OnAreaClear(group);
					else
					{
						group.UpdateTarget(m_fDismountDistance, NEW_COORDINATES_DISTANCE);
					}
				}
			}
		}

		if (m_fAlarm_ms >= 0 && m_aEnemies.IsEmpty() && time - m_fLastReport_ms > m_fStandDownTime * 1000)
		{
			m_fAlarm_ms = -1;
			Log("alarm is over");
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void OnAreaClear(notnull SLB_CommandedGroup group)
	{
		SLB_KnownEnemy searched = group.m_Target;
		Log(group.m_sName + " reports the area clear");
		group.Return();
		if (!searched || searched.GetAge() < ENEMY_LOST_S)
			return;

		// Nobody is there any more
		foreach (SLB_CommandedGroup other : m_aGroups)
		{
			if (other.m_Target == searched)
				other.m_Target = null;
		}

		m_aEnemies.RemoveItem(searched);
	}

	//------------------------------------------------------------------------------------------------
	protected void Decide(float time)
	{
		if (m_eObjective == SLB_EObjective.SEIZE)
			AdvanceToObjective();

		foreach (SLB_KnownEnemy enemy : m_aEnemies)
		{
			if (time - enemy.m_fFirstReport_ms > m_fDecisionDelay * 1000)
				DecideAbout(enemy, time);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Groups with nothing to do go to the objective
	protected void AdvanceToObjective()
	{
		foreach (SLB_CommandedGroup group : m_aGroups)
		{
			if (!group.IsAlive() || group.m_eTask != SLB_ETask.PATROL || group.m_eOrder != SLB_EOrder.NONE || group.IsEngaged() || group.m_Group.GetCurrentWaypoint())
				continue;

			if (vector.DistanceXZ(group.GetPosition(), GetOrigin()) > m_fObjectiveRadius)
				group.AdvanceTo(GetOrigin());
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Is there enough in the fight, and if not, who can help? One order at a time.
	protected void DecideAbout(notnull SLB_KnownEnemy enemy, float time)
	{
		int committed;
		int present;
		bool engaged;
		bool investigating;
		foreach (SLB_CommandedGroup group : m_aGroups)
		{
			if (!group.IsAlive())
				continue;

			// Whoever is shot at knows that it is more than a noise, whether he can see them or not
			if (!engaged && group.IsEngaged() && vector.DistanceXZ(group.GetPosition(), enemy.m_vPosition) < NEAR_ENEMY_DISTANCE)
				engaged = true;

			if (group.m_eOrder == SLB_EOrder.FALL_BACK)
				continue;

			if (group.IsAttacking() && group.m_Target == enemy)
			{
				committed += group.GetStrength();
				if (vector.DistanceXZ(group.GetPosition(), enemy.m_vPosition) < NEAR_ENEMY_DISTANCE)
					present += group.GetStrength();

				investigating = true;
				continue;
			}

			if (group.m_eTask == SLB_ETask.DEFEND || !group.IsEngaged() || vector.DistanceXZ(group.GetPosition(), enemy.m_vPosition) > NEAR_ENEMY_DISTANCE)
				continue;

			// Pinned groups keep the enemy busy, but cannot decide the fight
			int strength = group.GetStrength();
			if (group.IsPinned())
				strength = strength / 2;

			committed += strength;
			present += strength;
		}

		HoldOrAttack(enemy, present);

		// Shots in the distance: one patrol has a look, that is all
		if (!enemy.m_bSeen && !engaged)
		{
			if (!investigating)
				Investigate(enemy);
			return;
		}

		if (m_bSendWholeReserve && IsReserveReady(time))
		{
			SLB_CommandedGroup reserve = FindNearestFree(enemy, SLB_ETask.RESERVE, float.MAX);
			if (reserve)
			{
				SLB_EOrder reserveOrder = SLB_EOrder.FLANK_ATTACK;
				if (enemy.GetAge() > ENEMY_LOST_S)
					reserveOrder = SLB_EOrder.CLEARANCE_PATROL;

				GiveAttackOrder(reserve, reserveOrder, enemy);
				return;
			}
		}

		// A fight which drags on needs more people
		float stalled = Math.Clamp((time - enemy.m_fFirstReport_ms) / STALLED_FIGHT_MS - 1, 0, 2);
		float needed = Math.Max(2, enemy.m_iStrength) * m_fForceRatio * (1 + stalled);
		if (committed >= needed && enemy.GetAge() < ENEMY_LOST_S)
			return;

		if (enemy.GetAge() > ENEMY_LOST_S && investigating)
			return;

		SLB_EOrder order = SLB_EOrder.FRONTAL_ATTACK;
		if (engaged || investigating || Math.RandomFloat(0, 1) < 0.5)
			order = SLB_EOrder.FLANK_ATTACK;

		if (enemy.GetAge() > ENEMY_LOST_S)
			order = SLB_EOrder.CLEARANCE_PATROL;

		SLB_CommandedGroup support = FindNearestFree(enemy, SLB_ETask.PATROL, m_fSupportDistance);
		if (!support)
			support = FindNearestFree(enemy, SLB_ETask.DEFEND, m_fSupportDistance, null, true);

		SLB_CommandedGroup holding = FindHolding(enemy);
		if (support && holding)
		{
			ComeToHelp(support, holding, enemy);
			return;
		}

		if (support)
		{
			GiveAttackOrder(support, order, enemy);
			return;
		}

		if (IsReserveReady(time))
		{
			support = FindNearestFree(enemy, SLB_ETask.RESERVE, float.MAX);
			if (support)
			{
				GiveAttackOrder(support, order, enemy);
				return;
			}
		}

		SendDefenders(enemy, committed);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsReserveReady(float time)
	{
		return m_fAlarm_ms >= 0 && time - m_fAlarm_ms > m_fReserveDelay * 1000;
	}

	//------------------------------------------------------------------------------------------------
	//! Patrols which were ambushed attack when they can win, otherwise they fix the enemy until help arrives
	protected void HoldOrAttack(notnull SLB_KnownEnemy enemy, int present)
	{
		foreach (SLB_CommandedGroup group : m_aGroups)
		{
			if (!group.IsAlive() || (group.m_eTask != SLB_ETask.PATROL && group.m_eTask != SLB_ETask.RESERVE) || vector.DistanceXZ(group.GetPosition(), enemy.m_vPosition) > NEAR_ENEMY_DISTANCE)
				continue;

			if (group.m_eOrder == SLB_EOrder.FALL_BACK)
				continue;

			if (IsOutnumbered(group, enemy, present))
			{
				HelpOutnumbered(group, enemy);
				continue;
			}

			bool enough = present >= enemy.m_iStrength;
			if (group.m_eOrder == SLB_EOrder.HOLD && group.m_Target == enemy && enough && !group.IsPinned())
			{
				Log(group.m_sName + " may attack");
				group.Resume();
			}
			else if (group.m_eOrder == SLB_EOrder.NONE && group.IsEngaged() && (!enough || group.IsPinned()))
			{
				Log(group.m_sName + " holds and waits for support");
				group.Hold(enemy);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsOutnumbered(notnull SLB_CommandedGroup group, notnull SLB_KnownEnemy enemy, int present)
	{
		if ((group.m_eOrder != SLB_EOrder.NONE && group.m_eOrder != SLB_EOrder.HOLD) || !group.IsEngaged())
			return false;

		int own = Math.Max(present, group.GetStrength());
		return enemy.m_iStrength >= own * m_fOutnumberedRatio || (group.IsPinned() && enemy.m_iStrength >= own);
	}

	//------------------------------------------------------------------------------------------------
	//! The other squads know where the patrol is and tell it what is best: stay, or come to us
	protected void HelpOutnumbered(notnull SLB_CommandedGroup group, notnull SLB_KnownEnemy enemy)
	{
		// Help is on the way
		SLB_CommandedGroup helper = FindSupporter(group);
		if (helper)
			return;

		if (group.m_eOrder == SLB_EOrder.HOLD && SLB_Utils.GetTime() - group.m_fOrder_ms < HOLD_REVIEW_MS)
			return;

		helper = FindNearestFree(enemy, SLB_ETask.PATROL, m_fSupportDistance, group);
		if (!helper && m_fAlarm_ms >= 0 && SLB_Utils.GetTime() - m_fAlarm_ms > m_fReserveDelay * 1000)
			helper = FindNearestFree(enemy, SLB_ETask.RESERVE, float.MAX, group);

		SLB_CommandedGroup refuge;
		// Without smoke it is worse to run through heavy fire than to stay, at least for a while
		bool canRun = group.GetSuppression() < HEAVY_FIRE || group.m_iReviews >= HOLD_REVIEWS_MAX;
		if (m_bAllowFallBack && canRun)
			refuge = FindRefuge(group, enemy);

		// Friends who are close are faster
		bool helperIsClose = helper && vector.DistanceXZ(helper.m_vKnownPosition, group.m_vKnownPosition) < m_fHelpDistance;
		if (refuge && !helperIsClose)
		{
			Log(string.Format("%1 to %2: fall back to us at %3", refuge.m_sName, group.m_sName, refuge.m_vKnownPosition));
			group.FallBack(refuge, enemy);
			return;
		}

		int reviews = group.m_iReviews;
		group.Hold(enemy);
		group.m_iReviews = reviews + 1;

		if (!helper)
		{
			Log(group.m_sName + " is outnumbered and holds, nobody can help yet");
			return;
		}

		ComeToHelp(helper, group, enemy);
	}

	//------------------------------------------------------------------------------------------------
	protected void ComeToHelp(notnull SLB_CommandedGroup helper, notnull SLB_CommandedGroup group, notnull SLB_KnownEnemy enemy)
	{
		Log(string.Format("%1 to %2: stay there, we are coming to help you", helper.m_sName, group.m_sName));
		helper.Support(group, enemy, m_fDismountDistance);
	}

	//------------------------------------------------------------------------------------------------
	//! A squad which holds against this enemy and which nobody is helping yet
	protected SLB_CommandedGroup FindHolding(notnull SLB_KnownEnemy enemy)
	{
		foreach (SLB_CommandedGroup group : m_aGroups)
		{
			if (group.IsAlive() && group.m_eOrder == SLB_EOrder.HOLD && group.m_Target == enemy && !FindSupporter(group))
				return group;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected SLB_CommandedGroup FindSupporter(notnull SLB_CommandedGroup group)
	{
		foreach (SLB_CommandedGroup other : m_aGroups)
		{
			if (other.IsAlive() && other.m_eOrder == SLB_EOrder.SUPPORT && other.m_Friend == group)
				return other;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! The garrison is best, another squad is good as well. Never past the enemy.
	protected SLB_CommandedGroup FindRefuge(notnull SLB_CommandedGroup group, notnull SLB_KnownEnemy enemy)
	{
		vector position = group.GetPosition();
		vector toEnemy = SLB_Utils.DirectionXZ(position, enemy.m_vPosition);
		SLB_CommandedGroup best;
		float bestScore = float.MAX;
		foreach (SLB_CommandedGroup other : m_aGroups)
		{
			if (other == group || !other.IsAlive() || other.m_eOrder == SLB_EOrder.FALL_BACK || other.GetStrength() < 2 || other.IsMounted())
				continue;

			float distance = vector.DistanceXZ(position, other.m_vKnownPosition);
			if (distance > m_fFallBackDistance || distance < 60 || vector.Dot(toEnemy, SLB_Utils.DirectionXZ(position, other.m_vKnownPosition)) > 0.5)
				continue;

			if (vector.DistanceXZ(other.m_vKnownPosition, enemy.m_vPosition) < vector.DistanceXZ(position, enemy.m_vPosition))
				continue;

			float score = distance - 10 * other.GetStrength();
			if (other.m_eTask == SLB_ETask.DEFEND)
				score -= 150;

			if (score < bestScore)
			{
				best = other;
				bestScore = score;
			}
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	protected void Investigate(notnull SLB_KnownEnemy enemy)
	{
		SLB_CommandedGroup patrol = FindNearestFree(enemy, SLB_ETask.PATROL, m_fSupportDistance);
		if (patrol)
			GiveAttackOrder(patrol, SLB_EOrder.INVESTIGATE, enemy);
		else
			SendDefenders(enemy, 0);
	}

	//------------------------------------------------------------------------------------------------
	//! Leaving good positions is the last choice, and somebody always stays
	protected void SendDefenders(notnull SLB_KnownEnemy enemy, int committed)
	{
		if (!m_bAllowCounterAttack || vector.DistanceXZ(enemy.m_vPosition, GetOrigin()) > m_fCounterAttackDistance)
			return;

		int staying;
		foreach (SLB_CommandedGroup group : m_aGroups)
		{
			if (!group.IsAlive() || group.m_eTask != SLB_ETask.DEFEND || group.IsAlarmReserve())
				continue;

			// One sortie at a time
			if (group.IsAttacking())
				return;

			staying++;
		}

		if (staying <= m_iMinDefenders)
			return;

		SLB_CommandedGroup sortie = FindNearestFree(enemy, SLB_ETask.DEFEND, float.MAX);
		if (!sortie)
			return;

		if (!enemy.m_bSeen || enemy.GetAge() > ENEMY_LOST_S)
			GiveAttackOrder(sortie, SLB_EOrder.CLEARANCE_PATROL, enemy);
		else if (committed + sortie.GetStrength() >= enemy.m_iStrength)
			GiveAttackOrder(sortie, SLB_EOrder.COUNTER_ATTACK, enemy);
	}

	//------------------------------------------------------------------------------------------------
	protected SLB_CommandedGroup FindNearestFree(notnull SLB_KnownEnemy enemy, SLB_ETask task, float maxDistance, SLB_CommandedGroup except = null, bool alarmReserveOnly = false)
	{
		SLB_CommandedGroup best;
		float bestDistance = maxDistance;
		foreach (SLB_CommandedGroup group : m_aGroups)
		{
			if (group == except || !group.IsAlive() || group.m_eTask != task || !group.m_bMayLeave || !group.IsFree() || group.GetStrength() < 2)
				continue;

			if (alarmReserveOnly && !group.IsAlarmReserve())
				continue;

			float distance = vector.DistanceXZ(group.m_vKnownPosition, enemy.m_vPosition);
			if (distance < bestDistance)
			{
				best = group;
				bestDistance = distance;
			}
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	protected void GiveAttackOrder(notnull SLB_CommandedGroup group, SLB_EOrder order, notnull SLB_KnownEnemy enemy)
	{
		Log(string.Format("order for %1: %2 at %3, %4 enemies, %5 m away", group.m_sName, typename.EnumToString(SLB_EOrder, order), enemy.m_vPosition, enemy.m_iStrength, Math.Round(vector.DistanceXZ(group.GetPosition(), enemy.m_vPosition))));
		group.Attack(order, enemy, m_fDismountDistance);
	}

	//------------------------------------------------------------------------------------------------
	protected void Log(string text)
	{
		if (m_bDebugLog)
			Print("[SLB HQ] " + m_sFaction + ": " + text);
	}
}
