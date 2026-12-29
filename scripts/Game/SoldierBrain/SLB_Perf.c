//! Where the time goes. Off unless somebody measures.
class SLB_Perf
{
	static bool s_bOn;
	protected static const int LONG_MS = 20;
	static bool s_bLog;		//!< Doors and gaps, one line for each
	protected static ref map<string, int> s_mTime = new map<string, int>();
	protected static ref map<string, int> s_mCalls = new map<string, int>();
	protected static ref map<string, int> s_mWorst = new map<string, int>();

	//------------------------------------------------------------------------------------------------
	static int Start()
	{
		if (!s_bOn)
			return 0;

		return System.GetTickCount();
	}

	//------------------------------------------------------------------------------------------------
	static void Stop(string name, int start)
	{
		if (!s_bOn)
			return;

		int time = System.GetTickCount(start);
		s_mTime.Set(name, s_mTime.Get(name) + time);
		s_mCalls.Set(name, s_mCalls.Get(name) + 1);
		if (time > LONG_MS)
			Print(string.Format("[SLB PERF] at once: %1 took %2 ms", name, time));

		if (time > s_mWorst.Get(name))
			s_mWorst.Set(name, time);
	}

	//------------------------------------------------------------------------------------------------
	//! Milliseconds since the last report
	static string Report()
	{
		string report;
		foreach (string name, int time : s_mTime)
		{
			if (time > 4)
				report += string.Format(" | %1 %2 ms, %3 x, worst %4", name, time, s_mCalls.Get(name), s_mWorst.Get(name));
		}

		s_mTime.Clear();
		s_mCalls.Clear();
		s_mWorst.Clear();
		return report;
	}
}
