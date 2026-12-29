//! THE switch for everything that is only there for testing.
//!
//! true turns all of this on, false turns all of it off:
//!  - the text over the men, the red, blue and green lines and spheres		(SLB_Brain.Draw)
//!  - what every man and every squad does, written to the log				(SLB_Brain.Log, SLB_Squad.Log)
//!  - doors, gaps, ways and openings, one line for each						(SLB_Perf.s_bLog)
//!  - the time every part of the mod takes, [SLB PERF]						(SLB_Perf.s_bOn)
//!  - how often somebody looks at a wall, [SLB LOOK]						(SLB_LookLog)
//!  - what every man of a test fight does, once a second, [SLB FIGHT]		(SLB_FightTest)
//!
//! With false a test fight still writes the score and the frames per second every five seconds.
//! For one group alone in a mission: the box "Debug" on its Soldier Brain component, that works with false, too.
//! Not part of the mod: the lists "Time per class" and "Time per function" belong to the script profiler of Workbench,
//! in the diagnostic menu of the running game.
class SLB_Debug
{
	static bool s_bOn = false;

	//! Only to compare the frames per second: groups with the component keep the AI of the base game,
	//! nothing of Soldier Brain runs for them. SLB_FightTest puts the garrison where it stood in the last fight with Soldier Brain.
	static bool s_bBaseGame = false;

	//! Only to measure: a test fight stops the thinking of all men every other second and a half.
	//! What a frame takes with and without it comes from the same fight and the same view then.
	static bool s_bAlternate = false;
	static bool s_bPaused;

	//! Only the time every part of the mod takes, [SLB PERF], and what single things cost, [SLB SPEED]
	static bool s_bTimes = false;

	//! Counted in any case, they cost nothing. The test fight prints them.
	static int s_iFriendlyHits;
	static int s_iThrows;
	static int s_iThrowsUp;			//!< To a floor above the hand
	static int s_iThrowsFailed;		//!< Bounced back or fell short
	static int s_iThrowsUpFailed;

	//------------------------------------------------------------------------------------------------
	static void Say(string text)
	{
		if (s_bOn)
			Print(text);
	}
}
