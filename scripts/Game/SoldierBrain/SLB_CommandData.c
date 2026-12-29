enum SLB_ERole
{
	MOBILE,		//!< Goes along its waypoints and attacks what it meets
	GARRISON,	//!< Holds the buildings at its place
	BUNKER		//!< The same, kept so that settings of the older mod fit
}

enum SLB_ETask
{
	AUTOMATIC,	//!< Garrisons, bunkers and groups with a Defend waypoint defend, all others patrol
	DEFEND,		//!< Stays at its place, leaves it only for a counter-attack or a clearance patrol
	PATROL,		//!< Follows its waypoints until the commander needs it somewhere else
	RESERVE,	//!< Quick reaction force, waits until the alarm is raised
	INDEPENDENT	//!< Reports what it sees and listens to the radio, but takes no orders
}

[ComponentEditorProps(category: "Soldier Brain", description: "Optional. Add to an AI group to choose its task for the high command.")]
class SLB_CommandComponentClass : ScriptComponentClass
{
}

class SLB_CommandComponent : ScriptComponent
{
	[Attribute("0", UIWidgets.ComboBox, "What this group does for the high command", "", ParamEnumArray.FromEnum(SLB_ETask))]
	SLB_ETask m_eTask;

	[Attribute("1", UIWidgets.ComboBox, "Defenders only: how they fight once the alarm has been raised. Until then they follow their waypoints.", "", ParamEnumArray.FromEnum(SLB_ERole))]
	SLB_ERole m_eAlarmRole;

	[Attribute("1", UIWidgets.CheckBox, "Defenders only: the commander may send them on a counter-attack or a clearance patrol")]
	bool m_bMayLeave;
}

//! An enemy force on the map of the commander. He only knows what was reported, never where the enemy really is.
class SLB_KnownEnemy : Managed
{
	vector m_vPosition;			//!< Last known position
	int m_iStrength;			//!< Largest recent number
	bool m_bSeen;				//!< Somebody has seen them, not just heard shots
	float m_fFirstReport_ms;
	float m_fLastReport_ms;

	static const float MERGE_DISTANCE = 80;
	static const float MERGE_DISTANCE_HEARD = 150;	//!< Nobody can tell from a noise that it is a new enemy

	//------------------------------------------------------------------------------------------------
	void SLB_KnownEnemy(vector position)
	{
		m_vPosition = position;
		m_fFirstReport_ms = SLB_Utils.GetTime();
	}

	//------------------------------------------------------------------------------------------------
	void Update(vector position, int strength, bool seen)
	{
		// A sighting counts for more than a noise
		if (seen || !m_bSeen || GetAge() > 30)
			m_vPosition = position;

		m_iStrength = Math.Max(strength, Math.Round(m_iStrength * 0.8));
		if (seen)
			m_bSeen = true;

		m_fLastReport_ms = SLB_Utils.GetTime();
	}

	//------------------------------------------------------------------------------------------------
	float GetAge()
	{
		return (SLB_Utils.GetTime() - m_fLastReport_ms) * 0.001;
	}
}

//! A contact report on its way from a squad leader to the headquarters, or from there to a squad leader
class SLB_RadioMessage : Managed
{
	SLB_CommandedGroup m_Group;
	SLB_CommandedGroup m_From;		//!< Who called it in		//!< Sender of a report, receiver of an answer. Null when the sender is gone.
	IEntity m_Radioman;
	vector m_vPosition;
	int m_iStrength;
	bool m_bSeen;
	float m_fArrival_ms;
}
