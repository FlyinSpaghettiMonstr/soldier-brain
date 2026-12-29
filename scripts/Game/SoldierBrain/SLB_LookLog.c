//! Only for tests: how often does a man who stands with his weapon up look at a wall, and at what was he then?
class SLB_LookLog
{
	protected static const float EVERY_MS = 30000;
	protected static const float SAMPLE_MS = 1000;
	protected static const float WALL = 1.6;		//!< [m]

	protected static ref map<string, int> s_mAll = new map<string, int>();
	protected static ref map<string, int> s_mWall = new map<string, int>();
	protected static ref map<SLB_Brain, float> s_mNext = new map<SLB_Brain, float>();
	protected static float s_fReport_ms;

	//------------------------------------------------------------------------------------------------
	static void Add(notnull SLB_Brain brain, SLB_Decision doing, float time)
	{
		if (!SLB_Perf.s_bLog || !doing || brain.GetBody().m_bMove || !brain.GetBody().m_bAim || brain.IsReloading())
			return;

		float next = s_mNext.Get(brain);
		if (time < next && next - time < 2 * SAMPLE_MS)
			return;

		s_mNext.Set(brain, time + SAMPLE_MS);
		ChimeraCharacter man = ChimeraCharacter.Cast(brain.GetEntity());
		if (!man || !man.GetCharacterController() || !man.GetCharacterController().GetAimingComponent())
			return;

		string side = "attacker ";
		if (brain.IsStationary())
			side = "defender ";

		string name = side + doing.GetName();
		s_mAll.Set(name, s_mAll.Get(name) + 1);
		vector direction = man.GetCharacterController().GetAimingComponent().GetAimingDirectionWorld();
		if (SLB_Utils.GetClearDistance(man.EyePosition() + direction * 0.25, direction, 6, man) < WALL)
			s_mWall.Set(name, s_mWall.Get(name) + 1);

		if (time < s_fReport_ms && s_fReport_ms - time < 2 * EVERY_MS)
			return;

		s_fReport_ms = time + EVERY_MS;
		string report;
		foreach (string what, int count : s_mAll)
		{
			if (count > 4)
				report += string.Format(" | %1 %2 of %3", what, s_mWall.Get(what), count);
		}

		Print("[SLB LOOK] at a wall while standing:" + report);
	}
}
