enum SLB_EDoctrine
{
	NATO,		//!< Two fire teams: one bounds while the other one fires, then the assault
	SOVIET,		//!< No fire teams: the machine gun and most of the others fire, a few men at a time rush forward
	MILITIA		//!< No bounding, a loose crowd which pushes on
}

enum SLB_EExperience
{
	GREEN,
	REGULAR,
	VETERAN,
	ELITE
}

//! What experience changes. Better men fire more and take fire better. Nobody of them is a sniper.
class SLB_Experience
{
	protected static ref array<float> s_aError = {1.6, 1.25, 1, 0.85};			//!< Aim
	protected static ref array<float> s_aErrorSuppressed = {2.5, 1.6, 0.9, 0.5};	//!< How much worse it gets under fire
	protected static ref array<float> s_aPause = {1.7, 1.2, 0.95, 0.75};			//!< Between two bursts
	protected static ref array<float> s_aPauseSuppressed = {1.8, 1, 0.5, 0.2};
	protected static ref array<float> s_aFelt = {1.35, 1, 0.75, 0.55};			//!< How much of the incoming fire gets to him
	protected static ref array<float> s_aHide = {1.6, 0.9, 0.4, 0.15};			//!< Longer behind cover under fire

	static float GetError(SLB_EExperience experience, float suppression) { return s_aError[experience] * (1 + s_aErrorSuppressed[experience] * suppression); }
	static float GetPause(SLB_EExperience experience, float suppression) { return s_aPause[experience] * (1 + s_aPauseSuppressed[experience] * suppression); }
	static float GetHide(SLB_EExperience experience, float suppression) { return 1 + s_aHide[experience] * suppression; }
	static float GetFelt(SLB_EExperience experience) { return s_aFelt[experience]; }
}

[ComponentEditorProps(category: "GameScripted/AI", description: "Gives this group the Soldier Brain. Without it a group keeps the AI of the base game.")]
class SLB_BrainComponentClass : ScriptComponentClass
{
}

//! The switch: only groups with this component get the new brain
class SLB_BrainComponent : ScriptComponent
{
	[Attribute("0", UIWidgets.ComboBox, "How the group attacks", "", ParamEnumArray.FromEnum(SLB_EDoctrine), category: "Soldier Brain")]
	protected SLB_EDoctrine m_eDoctrine;

	[Attribute("1", UIWidgets.ComboBox, "Better men fire more and are suppressed less. They aim only slightly better.", "", ParamEnumArray.FromEnum(SLB_EExperience), category: "Soldier Brain")]
	protected SLB_EExperience m_eExperience;

	[Attribute("0", UIWidgets.CheckBox, "They hold the building next to the group and never leave it", category: "Soldier Brain")]
	protected bool m_bGarrison;

	[Attribute("1", UIWidgets.CheckBox, "A garrison is already inside when the mission starts", category: "Soldier Brain")]
	protected bool m_bStartInside;

	[Attribute("1", UIWidgets.CheckBox, "A garrison has ammunition in its building: magazines, and up to three more grenades for each man who had one", category: "Soldier Brain")]
	protected bool m_bStock;

	[Attribute("0", UIWidgets.CheckBox, "Shows above each man what he decides, and writes it to the log", category: "Soldier Brain")]
	protected bool m_bDebug;

	protected SCR_AIGroup m_Group;
	protected static const int ATTACH_MS = 1000;

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		SetEventMask(owner, EntityEvent.INIT);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		m_Group = SCR_AIGroup.Cast(owner);
		if (!m_Group || !GetGame().InPlayMode() || !Replication.IsServer())
			return;

		if (SLB_Debug.s_bBaseGame)
			return;

		SLB_Squad squad = m_Group.SLB_GetSquad();
		squad.m_eDoctrine = m_eDoctrine;
		squad.m_eExperience = m_eExperience;
		m_bDebug = m_bDebug || SLB_Debug.s_bOn;
		squad.m_bDebug = m_bDebug;
		squad.m_bStock = m_bStock;
		if (m_bDebug)
			SLB_Perf.s_bLog = true;
		squad.SetGroup(m_Group);
		if (m_bGarrison)
			squad.SetGarrison(owner.GetOrigin(), m_bStartInside);
		else
			squad.StartAsleep();

		// Men appear one after the other, and some join later
		GetGame().GetCallqueue().CallLater(Attach, ATTACH_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Attach);
	}

	//------------------------------------------------------------------------------------------------
	protected void Attach()
	{
		if (!m_Group)
			return;

		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			SCR_AIUtilityComponent utility = SCR_AIUtilityComponent.Cast(agent.FindComponent(SCR_AIUtilityComponent));
			if (!utility || !utility.m_OwnerEntity || utility.m_SLB_Brain || !SLB_Utils.IsAlive(utility.m_OwnerEntity))
				continue;

			if (!utility.SLB_GiveBrain())
				continue;

			utility.m_SLB_Brain.m_bDebug = m_bDebug;
			if (m_Group.SLB_GetSquad().IsStationary())
				agent.SetPermanentLOD(0);
		}
	}
}

modded class SCR_AIGroupUtilityComponent
{
	//------------------------------------------------------------------------------------------------
	//! After a fight nobody remembers his part of the order any more: give it again
	void SLB_RepeatOrders()
	{
		m_bNewGroupMemberAdded = true;
	}
}
