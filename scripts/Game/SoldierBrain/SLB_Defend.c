enum SLB_EDefend
{
	GO,
	HIDE,
	OUT,
	BLIND,
	INSIDE
}

//! The garrison fights for its house: up at the window, a burst, down again, up at the next one.
//! Whoever stays away from the windows cannot keep anybody from walking up to the door.
class SLB_Defend : SLB_Decision
{
	override float GetHighest() { return 82.5; }

	protected SLB_Post m_Post;
	protected SLB_EDefend m_eStep;
	protected float m_fStepStart_ms;
	protected float m_fStepEnd_ms;
	protected float m_fNextSearch_ms;
	protected float m_fBurstEnd_ms;
	protected int m_iPeeks;
	protected int m_iPeeksMax;
	protected int m_iShotAt;		//!< So often he was shot at in this window
	protected SLB_EArmPose m_ePose;
	protected bool m_bAside;		//!< Nothing to duck behind, so he steps beside the window
	protected bool m_bSuppresses;
	protected vector m_vStand;		//!< A step back from the sill, or the wall pushes the barrel up
	protected int m_iAmmo;			//!< When he came up
	protected static const float SILL_GAP = 0.55;
	protected static const float AIM_MS = 1100;		//!< Up, weapon on him: before that nothing was won
	protected static const float LONGEST_MS = 4500;

	protected static const float CONTACT_AGE_S = 60;
	protected static const float SUPPRESS_AGE_S = 15;	//!< Between bursts he goes down, so a magazine lasts
	protected static const float SUPPRESS_AGE_GUNNER_S = 40;
	protected static const float ANGLE = 65;

	override string GetName()
	{
		switch (m_eStep)
		{
			case SLB_EDefend.GO:	return "TO WINDOW";
			case SLB_EDefend.HIDE:	return "WINDOW HIDE";
			case SLB_EDefend.BLIND:	return "BLIND FIRE";
			case SLB_EDefend.INSIDE:	return "GUARDS INSIDE";
		}

		if (m_iLean != 0)
			return "WINDOW LEAN";

		return "WINDOW";
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody who is in the house already is fought in the house, not from the window
	protected bool IsOutside(notnull SLB_Contact contact)
	{
		SLB_PostSet house = m_Brain.GetSquad().FindBuildingAt(m_Brain.GetPosition());
		return house && !(house.Contains(contact.m_vPosition) && SLB_Utils.IsIndoors(contact.m_vPosition));
	}

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		SLB_Squad squad = m_Brain.GetSquad();
		if (!squad || !squad.IsStationary() || m_Brain.GetTask() != SLB_ETaskType.NONE || squad.IsWaitingToStart(m_Brain) || m_Brain.m_bOnRoof)
			return 0;

		SLB_Contact contact = m_Brain.GetMain();
		bool known = contact && contact.GetAge() < CONTACT_AGE_S;
		if (known && !IsOutside(contact) && !(active && m_eStep == SLB_EDefend.INSIDE))
			return 0;

		// Quiet: only to the window, it is better than waiting in the middle of a room
		float rating = 82;
		if (!known)
			rating = 20;

		if (active)
		{
			if (m_eStep == SLB_EDefend.INSIDE)
			{
				// Something keeps him from getting there: not standing at a window for it
				if (!m_Brain.HasArrived() && !m_bTurned && Now() - m_fStepStart_ms > 900 && (!m_Body.m_bMove || m_Brain.IsMoveFailing()))
				{
					m_Brain.Log(string.Format("does not get to his place inside %1 from %2, moves %3", m_vInside, m_Brain.GetPosition(), m_Body.m_bMove));
					m_aNoWay.Insert(m_vInside);
					m_fNextSearch_ms = 0;
					return 0;
				}

				// They know this edge, and a wooden door stops nothing
				if (m_iInsideShot > 1 && !(contact && contact.m_bVisible))
				{
					m_Brain.Log("they know this edge, takes another place inside");
					m_aNoWay.Insert(m_vInside);
					m_iInsideShot = 0;
					m_fNextSearch_ms = 0;
					return 0;
				}

				if (m_aNoWay.Count() > 3)
					m_aNoWay.RemoveOrdered(0);

				// They come through another door than the one he covers
				if (!known || Now() > m_fStepEnd_ms || (m_Brain.HasArrived() && Now() - m_fStepStart_ms > 3000 && IsWrongDoor(contact)))
				{
					m_fNextSearch_ms = 0;
					return 0;
				}

				return 82.5;
			}

			if (!m_Post || (m_eStep == SLB_EDefend.GO && (GetDuration() > 25 || m_Brain.IsMoveFailing())))
			{
				// Not the same one again and again
				if (m_Post)
				{
					m_Brain.Log(string.Format("does not get to the window place %1 from %2", m_vStand, m_Brain.GetPosition()));
					m_aNoWay.Insert(m_vStand);
					if (m_aNoWay.Count() > 4)
						m_aNoWay.RemoveOrdered(0);
				}

				m_fNextSearch_ms = Math.Max(m_fNextSearch_ms, SLB_Utils.GetTime() + 3000);
				return 0;
			}

			return rating;
		}

		float time = SLB_Utils.GetTime();
		if (time < m_fNextSearch_ms || (m_Brain.m_vStartStair != vector.Zero && m_Brain.GetStair()))
			return 0;

		m_fNextSearch_ms = time + 1000;
		m_bInside = false;
		m_bFar = known && vector.Distance(contact.m_vPosition, m_Brain.GetPosition()) > FAR;
		bool window = !m_bInsideNext && time >= m_fNoWindow_ms && !(known && IsAtTheWall(contact)) && squad.MayTakeWindow(m_Brain, m_bFar || !known);
		if (window)
		{
			m_bInSteps = true;
			m_bGoesOn = false;
			window = FindWindow(contact, known, 0);
			m_bInSteps = false;

			// Whatever is left to look at waits for the next call, so that nobody notices it
			if (!window && known)
			{
				m_bInsideNext = !m_bGoesOn;
				m_fNextSearch_ms = time;
				return 0;
			}
		}

		if (!window)
		{
			// Only what was begun a moment ago goes on
			if (!m_bInsideNext)
				m_bGoesOn = false;

			m_bInsideNext = false;
			if (!known)
				return 0;

			bool inside = FindInside(contact);
			if (m_bGoesOn)
			{
				m_bInsideNext = true;
				m_fNextSearch_ms = time;
				return 0;
			}

			if (!inside)
				return 0;

			m_bInside = true;
			m_sReason = "stays inside and covers the way in";
			return 78;
		}

		m_sReason = "takes a window";
		return rating;
	}

	protected bool m_bInSteps;		//!< The search may stop after a while and go on in the next call
	protected bool m_bGoesOn;		//!< It did
	protected bool m_bInsideNext;	//!< No window for him, the next call looks for a place inside
	protected int m_iWindowFrom;
	protected static const int SEARCH_MS = 8;
	protected ref array<vector> m_aViews = {};	//!< Where one sees far from this window
	protected vector m_vLook;
	protected static const float VIEW_FAR = 150;
	protected static const int VIEWS_MAX = 8;
	protected static const int WINDOWS_TRIED = 5;

	//------------------------------------------------------------------------------------------------
	//! How far one sees out of a window, over the ground as it is and also to the sides of it
	protected float GetView(notnull SLB_Post post, array<vector> views)
	{
		vector eye = post.m_vPosition + post.m_vDirection * 0.8 + "0 1.5 0";
		float best;
		array<float> distances = {};
		array<vector> places = {};
		for (int i = -4; i <= 4; i++)
		{
			vector place = eye + SLB_Utils.RotateY(post.m_vDirection, 12 * i) * VIEW_FAR;
			place[1] = GetGame().GetWorld().GetSurfaceY(place[0], place[2]) + 1.2;
			float distance = SLB_Utils.GetClearDistance(eye, vector.Direction(eye, place).Normalized(), VIEW_FAR);
			best = Math.Max(best, distance);
			distances.Insert(distance);
			places.Insert(place);
		}

		if (views)
		{
			views.Clear();
			foreach (int k, vector there : places)
			{
				if (distances[k] > 0.5 * best)
					views.Insert(there);
			}
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	protected bool FindWindow(SLB_Contact contact, bool known, float distanceMin)
	{
		vector me = m_Brain.GetPosition();
		SLB_PostSet house = m_Brain.GetSquad().FindBuildingAt(me);
		if (!house)
			return false;

		SLB_Holes.Get(house);
		vector direction = m_Brain.GetFacing();
		float angle = 180;
		if (known)
		{
			direction = SLB_Utils.DirectionXZ(me, contact.m_vPosition);
			angle = ANGLE;
		}

		// Known: only a window from where he sees that place. Whoever has none watches the door from inside.
		// The look for a place beside the frame is the expensive part: the best few windows only
		array<SLB_Post> posts = {};
		array<float> scores = {};
		array<vector> places = {};
		int views;
		foreach (SLB_Post post : house.m_aPosts)
		{
			if (vector.Dot(post.m_vDirection, direction) < Math.Cos(angle * Math.DEG2RAD) || vector.Distance(post.m_vPosition, me) < distanceMin || !house.IsFree(post, m_Brain))
				continue;

			float score = post.m_fScore - 0.2 * vector.Distance(post.m_vPosition, me);

			// Up and down the stairs only when there is nothing here, and never into those who are coming in
			if (Math.AbsFloat(post.m_vPosition[1] - me[1]) > 1.5)
			{
				if (known && vector.Distance(contact.m_vPosition, me) < STAIRS_ENEMY)
					continue;

				score -= 5;
			}

			// Quiet: every side of the house has somebody who looks out, first where one can see far
			if (!known)
			{
				// Bushes or the next wall right in front of it: nothing to look at
				if (post.m_fView < 0)
				{
					views++;
					if (views > VIEWS_MAX)
						continue;

					post.m_fView = GetView(post, null);
				}

				float view = post.m_fView;
				if (view < 12)
					continue;

				score += view / 15;
				vector report;
				if (m_Brain.GetSquad().GetReport(report))
					score += REPORT_BONUS * vector.Dot(post.m_vDirection, SLB_Utils.DirectionXZ(me, report));

				if (m_Brain.GetSquad().IsSideWatched(m_Brain, post.m_vDirection))
					score -= 8;
			}

			// Far down the list anyway
			if (posts.Count() >= WINDOWS_TRIED && score <= scores[WINDOWS_TRIED - 1])
				continue;

			vector place = FindStand(post);
			if (m_Brain.GetSquad().IsMateWithin(m_Brain, place, 2.2))
				continue;

			int index = posts.Count();
			while (index > 0 && scores[index - 1] < score)
			{
				index--;
			}

			posts.InsertAt(post, index);
			scores.InsertAt(score, index);
			places.InsertAt(place, index);
		}

		SLB_Post found;
		vector stand;
		int beside;
		int first;
		int since = System.GetTickCount();
		if (m_bInSteps)
			first = m_iWindowFrom;

		m_iWindowFrom = 0;
		for (int i = first; i < posts.Count() && i < WINDOWS_TRIED && !found; i++)
		{
			if (m_bInSteps && i > first && System.GetTickCount(since) > SEARCH_MS)
			{
				m_iWindowFrom = i;
				m_bGoesOn = true;
				return false;
			}

			vector goal = posts[i].m_vPosition + posts[i].m_vDirection * 6 + "0 1.4 0";
			if (known)
				goal = GetOutside(places[i], contact);

			vector spot;
			int side;
			if (!FindPlaceAt(places[i], goal, posts[i], spot, side) || IsNoWay(spot) || m_Brain.GetSquad().IsForbidden(me, spot))
				continue;

			found = posts[i];
			stand = spot;
			beside = side;
		}

		if (!found)
			return false;

		Release();
		m_Post = found;
		m_vStand = stand;
		m_iSide = beside;
		m_Post.m_Occupant = m_Brain;
		m_Brain.m_vWindowSide = m_Post.m_vDirection;
		m_vLook = vector.Zero;
		if (!known)
			m_Brain.Log(string.Format("looks out at %1, sees %2 m far", m_vStand, GetView(m_Post, m_aViews)));

		m_Brain.GetSquad().SetAtWindow(m_Brain, true);
		return true;
	}

	protected bool m_bFar;		//!< They are a long way off: every window counts, also one with a poor hiding place
	protected static const float FAR = 40;
	protected static const float STAIRS_ENEMY = 25;
	protected static const float REPORT_BONUS = 6;	//!< The radio said where they come from
	protected int m_iSide;		//!< Beside the frame he leans to this side, 0: low behind the sill
	protected float m_fNextLook_ms;
	protected vector m_vLeanGoal;	//!< What he sees from there when he leans

	//------------------------------------------------------------------------------------------------
	//! Beside the frame where nobody outside sees him, or low behind a sill which really hides him
	protected bool FindPlaceAt(vector stand, vector goal, notnull SLB_Post post, out vector spot, out int side)
	{
		// The bar in the middle of the window may be right in front of him, so beside him as well
		vector right = SLB_Utils.RightOf(SLB_Utils.DirectionXZ(stand, goal));
		array<vector> goals = {goal, goal + right * 0.9, goal - right * 0.9, goal + right * 1.8, goal - right * 1.8};
		foreach (vector beside : goals)
		{
			if (m_Brain.FindLeanSpotAt(stand, beside, 2.8, spot, side) && !m_Brain.GetSquad().IsMateWithin(m_Brain, spot, 1.5))
			{
				m_vLeanGoal = beside;
				return true;
			}
		}

		side = 0;
		spot = stand;
		// The top of the helmet counts, not the eyes
		vector low = stand + Vector(0, SLB_Utils.GetEyeHeight(ECharacterStance.CROUCH) - 0.27, 0);	// Ducked
		if (!post.m_bHasParapet || (!m_bFar && SLB_Utils.IsLineClear(low, low + vector.Direction(low, goal).Normalized() * 1.8, m_Brain.GetEntity())))
			return false;

		vector high = low + "0 0.45 0";
		m_Brain.Log(string.Format("no place beside the window at %1, only the sill, over it to %2: %3", stand, goal, SLB_Utils.FindAnythingBetween(high, goal, m_Brain.GetEntity())));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected vector FindStand(notnull SLB_Post post)
	{
		vector back;
		if (m_Brain.FindOnNavmesh(post.m_vPosition - post.m_vDirection * SILL_GAP, 0.3, back) && Math.AbsFloat(back[1] - post.m_vPosition[1]) < 0.4)
		{
			vector eye = back + Vector(0, SLB_Utils.GetEyeHeight(post.m_eFireStance), 0);
			if (SLB_Utils.IsLineClear(eye, eye + post.m_vDirection * 5, m_Brain.GetEntity()))
				return back;
		}

		return post.m_vPosition;
	}

	//------------------------------------------------------------------------------------------------
	protected bool SeesFrom(vector place, notnull SLB_Post post, notnull SLB_Contact contact)
	{
		vector eye = place + Vector(0, SLB_Utils.GetEyeHeight(post.m_eFireStance), 0);
		return SLB_Utils.IsLineClear(eye, vector.Lerp(eye, contact.GetAimPoint(), 0.7), m_Brain.GetEntity());
	}

	//------------------------------------------------------------------------------------------------
	protected void Release()
	{
		m_bWindowNext = false;
		if (m_Post && m_Post.m_Occupant == m_Brain)
			m_Post.m_Occupant = null;

		m_Post = null;
		m_Brain.GetSquad().SetAtWindow(m_Brain, false);
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_Brain.LeaveCover("to the window");
		m_ePose = SLB_EArmPose.NONE;
		m_iLean = 0;
		if (!m_bInside)
		{
			Go(SLB_Utils.GetTime());
			return;
		}

		float stay = 20000;
		if (m_bFar)
			stay = 4000;

		SetStep(SLB_EDefend.INSIDE, SLB_Utils.GetTime(), stay);
		m_iInsideShot = 0;
		m_bTurned = false;
		m_eInsideStance = FindInsideStance();
		m_Brain.Log(string.Format("place inside: lean %1, stance %2, %3 m from the way in", m_iInsideLean, m_eInsideStance, vector.Distance(m_vInside, m_vInsideWatch)));
		m_bInsideOut = false;
		m_eInsidePose = SLB_EArmPose.NONE;
		m_fInsideNext_ms = 0;
		m_Body.m_fLean = 0;
		m_Body.m_eStance = ECharacterStance.STAND;
		m_Body.MoveTo(m_vInside, EMovementType.RUN);
	}

	protected bool m_bLooks;
	protected bool m_bInside;
	protected vector m_vInside;
	protected vector m_vInsideWatch;
	protected int m_iLean;

	//------------------------------------------------------------------------------------------------
	protected float Now()
	{
		return SLB_Utils.GetTime();
	}

	//------------------------------------------------------------------------------------------------
	//! Out of sight of everybody outside, a few steps from a way in, and not beside a mate
	protected bool FindInside(notnull SLB_Contact contact)
	{
		vector me = m_Brain.GetPosition();
		SLB_PostSet house = m_Brain.GetSquad().FindBuildingAt(me);
		if (!house)
			return false;

		int measure = SLB_Perf.Start();
		bool found = FindInsideOf(house, contact, me);
		SLB_Perf.Stop("    defend inside", measure);
		return found;
	}

	//------------------------------------------------------------------------------------------------
	//! In parts: first which rooms there are, then a few of them in each call until m_bGoesOn is false
	protected bool FindInsideOf(notnull SLB_PostSet house, notnull SLB_Contact contact, vector me)
	{
		int since = System.GetTickCount();
		if (m_bGoesOn && m_aRooms)
			return TryRooms(since);

		m_bGoesOn = false;
		m_bAnyRoom = false;
		vector enemyEye = contact.m_vPosition + "0 1.5 0";
		float best = -float.MAX;
		array<vector> rooms = {};
		array<vector> ways = {};
		array<float> scores = {};
		m_aRooms = rooms;
		m_aRoomWays = ways;
		m_aRoomScores = scores;
		m_iRoomsTried = 0;
		foreach (int index, vector room : house.m_aPlaces)
		{
			if (Math.AbsFloat(room[1] - me[1]) > 1 || vector.Distance(room, me) > 12 || m_Brain.GetSquad().IsMateWithin(m_Brain, room, 2.5))
				continue;

			vector eye = room + "0 1.4 0";
			if (IsNoWay(room))
				continue;

			// New rooms take a while to look through: the rest in the next frame
			if (System.GetTickCount(since) > SEARCH_MS && !house.KnowsRoomWays(index))
			{
				m_aRooms = null;
				m_bGoesOn = true;
				return false;
			}

			SLB_RoomWays seen = house.GetRoomWays(index, m_Brain);
			if (seen.m_bDoorway)
				continue;

			// The way in which he sees from here, for a place beside that line
			bool open;
			float score = -0.3 * vector.Distance(room, me);
			float nearest_way = float.MAX;
			vector entry;
			foreach (SLB_Post way : seen.m_aWays)
			{
				// The door they are at, not the one behind the house
				float gap = vector.Distance(way.m_vPosition, contact.m_vPosition);
				if (gap >= nearest_way)
					continue;

				open = true;
				nearest_way = gap;
				entry = way.m_vPosition + "0 1.3 0";
			}

			if (open)
			{
				rooms.Insert(room);
				ways.Insert(entry);

				// Every way in gets a man, but when they stand at one of them, that one counts
				float weight = 0.8;
				if (nearest_way < 7)
					weight = 2;

				foreach (SLB_Brain mate : m_Brain.GetSquad().GetSoldiers())
				{
					vector guarded;
					if (mate && mate != m_Brain && mate.IsFit() && mate.GetGuarded(guarded) && vector.Distance(guarded, entry) < 2.5)
						score -= 5;
				}

				scores.Insert(score - weight * nearest_way);
			}

			// Nothing to lean around: out of the line of the door, never in the middle of it
			if (open || score <= best || SLB_Utils.IsLineClear(enemyEye, eye, m_Brain.GetEntity()))
				continue;

			best = score;
			m_bAnyRoom = true;
			m_vAnyRoom = room;
			m_vAnyWatch = contact.GetAimPoint();
		}

		return TryRooms(since);
	}

	protected ref array<vector> m_aRooms;
	protected ref array<vector> m_aRoomWays;
	protected ref array<float> m_aRoomScores;
	protected int m_iRoomsTried;
	protected bool m_bAnyRoom;		//!< Nothing to lean around there, but out of sight
	protected vector m_vAnyRoom;
	protected vector m_vAnyWatch;

	//------------------------------------------------------------------------------------------------
	protected bool TryRooms(int since)
	{
		array<vector> rooms = m_aRooms;
		array<vector> ways = m_aRoomWays;
		array<float> scores = m_aRoomScores;
		m_bGoesOn = false;

		// Around a frame, a corner or a piece of furniture he only shows his head
		while (m_iRoomsTried < 6 && !rooms.IsEmpty())
		{
			if (System.GetTickCount(since) > SEARCH_MS)
			{
				m_bGoesOn = true;
				return false;
			}

			m_iRoomsTried++;
			int nearest;
			for (int k = 1; k < rooms.Count(); k++)
			{
				if (scores[k] > scores[nearest])
					nearest = k;
			}

			vector spot;
			int side;
			if (m_Brain.FindLeanSpotAt(rooms[nearest], ways[nearest], 2.1, spot, side) && !IsNoWay(spot) && !m_Gun.IsFriendNear(spot + "0 1.4 0", vector.Direction(spot + "0 1.4 0", ways[nearest]).Normalized()) && !m_Brain.GetSquad().IsMateWithin(m_Brain, spot, 1.8))
			{
				m_vInside = spot;
				m_vInsideWatch = ways[nearest];
				m_iInsideLean = side;
				return true;
			}

			rooms.Remove(nearest);
			ways.Remove(nearest);
			scores.Remove(nearest);
		}

		if (!m_bAnyRoom)
			return false;

		m_iInsideLean = 0;
		m_vInside = m_vAnyRoom;
		m_vInsideWatch = m_vAnyWatch;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsWrongDoor(notnull SLB_Contact contact)
	{
		float now = Now();
		if (now < m_fNextDoor_ms || m_iInsideLean == 0 || contact.GetAge() > 6)
			return false;

		m_fNextDoor_ms = now + 400;

		SLB_PostSet house = m_Brain.GetSquad().FindBuildingAt(m_Brain.GetPosition());
		if (!house)
			return false;

		float mine = vector.Distance(m_vInsideWatch, contact.m_vPosition);
		foreach (SLB_Post way : house.m_aPosts)
		{
			if (!way.m_bHasParapet && vector.Distance(way.m_vPosition, contact.m_vPosition) < 7 && Math.AbsFloat(way.m_vPosition[1] - m_vInside[1]) < 1 && vector.Distance(way.m_vPosition, contact.m_vPosition) < mine - 5)
				return true;
		}

		return false;
	}

	protected float m_fNextDoor_ms;

	//------------------------------------------------------------------------------------------------
	bool GetGuarded(out vector way)
	{
		way = m_vInsideWatch;
		return m_eStep == SLB_EDefend.INSIDE && m_iInsideLean != 0;
	}

	//------------------------------------------------------------------------------------------------
	bool IsInsideWithoutEdge()
	{
		return m_eStep == SLB_EDefend.INSIDE && m_iInsideLean == 0;
	}

	//------------------------------------------------------------------------------------------------
	bool IsInside()
	{
		return m_eStep == SLB_EDefend.INSIDE;
	}

	protected ref array<vector> m_aNoWay = {};
	protected bool m_bTurned;

	//------------------------------------------------------------------------------------------------
	protected bool IsNoWay(vector place)
	{
		foreach (vector tried : m_aNoWay)
		{
			if (vector.Distance(tried, place) < 0.8)
				return true;
		}

		return false;
	}

	protected int m_iInsideLean;
	protected int m_iInsideShot;	//!< So often they shot at him behind this edge
	protected ECharacterStance m_eInsideStance = ECharacterStance.STAND;

	//------------------------------------------------------------------------------------------------
	//! Low is harder to hit, if he sees the way in from down there as well
	protected ECharacterStance FindInsideStance()
	{
		if (m_iInsideLean == 0)
			return ECharacterStance.CROUCH;

		vector eye = m_vInside + "0 0.98 0";
		vector head = eye + SLB_Utils.RightOf(SLB_Utils.DirectionXZ(m_vInside, m_vInsideWatch)) * (m_iInsideLean * SLB_Cover.LEAN_REACH);
		if (SLB_Utils.IsLineClear(eye, head, m_Brain.GetEntity()) && SLB_Utils.IsLineClear(head, m_vInsideWatch, m_Brain.GetEntity()))
			return ECharacterStance.CROUCH;

		return ECharacterStance.STAND;
	}

	protected bool m_bInsideOut;
	protected SLB_EArmPose m_eInsidePose;
	protected float m_fInsideBlind_ms;
	protected float m_fInsideNext_ms;

	//------------------------------------------------------------------------------------------------
	//! Leans out at the door, a burst, back behind the edge, and again
	protected void UpdateInsideLean(SLB_Contact contact)
	{
		float time = Now();
		bool visible = contact && contact.m_bVisible;
		if (time > m_fInsideNext_ms || (m_bInsideOut && m_Knowledge.IsShotAt(0.4) && m_Gun.GetAmmo() < m_iAmmo - 1))
		{
			m_bInsideOut = !m_bInsideOut;
			if (!m_bInsideOut && m_Knowledge.IsShotAt(1))
			{
				m_iInsideShot++;
				m_Brain.GetAdjust().OnShotAt();
			}

			SLB_Posture posture;
			if (m_bInsideOut)
				posture = m_Brain.GetAdjust().TakeAnswer();

			if (posture)
			{
				m_iInsideLean = posture.m_iLean;
				m_eInsideStance = posture.m_eStance;
				m_vInsideWatch = posture.m_vWatch;
				if (vector.DistanceXZ(posture.m_vPlace, m_Brain.GetPosition()) > 0.04)
					m_Body.Shift(posture.m_vPlace);

				m_Brain.Log(string.Format("ADJUSTS at the edge inside: sees %1 points of the way, step %2 m, lean %3, stance %4", posture.m_iSeen, vector.DistanceXZ(posture.m_vPlace, m_Brain.GetPosition()), posture.m_iLean, posture.m_eStance));
			}

			m_iAmmo = m_Gun.GetAmmo();
			m_fInsideNext_ms = time + Math.RandomFloat(700, 1700);
			if (m_bInsideOut)
				m_fInsideNext_ms = time + Math.RandomFloat(1500, 2600) + 500 * m_Brain.m_fNerve;
		}

		m_Body.m_eStance = m_eInsideStance;
		m_Body.m_fLean = 0;
		if (m_bInsideOut)
			m_Body.m_fLean = m_iInsideLean;

		// Shot at: the weapon stays out there, he does not
		if (!m_bInsideOut && time > m_fInsideBlind_ms && m_Knowledge.IsShotAt(2) && contact && m_Gun.HasAmmoToSpare())
		{
			m_fInsideBlind_ms = time + 2500;
			m_eInsidePose = m_Brain.FindBlindPose(m_vInsideWatch);
			if (m_eInsidePose != SLB_EArmPose.NONE)
				m_fInsideNext_ms = time + Math.RandomFloat(1200, 2200);
		}

		if (!m_bInsideOut && m_eInsidePose != SLB_EArmPose.NONE)
		{
			m_sReason = "blind around the edge at the door";
			m_Body.m_ePose = m_eInsidePose;
			m_Gun.Shoot(m_vInsideWatch, true);
			return;
		}

		if (m_eInsidePose != SLB_EArmPose.NONE)
			m_Brain.Log(string.Format("inside blind fire over, %1 rounds", m_Gun.m_iBlindShots));

		m_eInsidePose = SLB_EArmPose.NONE;
		m_Body.m_ePose = SLB_EArmPose.NONE;
		m_sReason = "leans to cover the door";
		if (!m_bInsideOut)
		{
			vector way = m_vInsideWatch;
			if (contact && contact.GetAge() < 60)
				way = contact.m_vPosition;

			m_Brain.GetAdjust().Ask(m_vInside, way, true);
			m_sReason = "behind the edge beside the door";
			m_Gun.Watch(m_vInsideWatch);
			return;
		}

		if (visible)
			m_Gun.Shoot(contact.GetAimPoint());
		else if (!contact || !m_Gun.PreFireAt(contact, m_vInsideWatch))
			m_Gun.Watch(m_vInsideWatch);
	}

	protected float m_fNextHold_ms;
	protected float m_fHoldBurst_ms;
	protected float m_fHoldPause_ms;

	//------------------------------------------------------------------------------------------------
	protected void HoldEntrance(vector entrance)
	{
		float time = Now();
		m_bTurned = true;
		m_Body.m_fLean = 0;
		m_Body.m_ePose = SLB_EArmPose.NONE;
		m_eInsidePose = SLB_EArmPose.NONE;
		if (time > m_fNextHold_ms)
		{
			m_fNextHold_ms = time + 2500;
			vector me = m_Brain.GetPosition();
			vector spot;
			int side;
			if (m_Brain.FindLeanSpotAt(me, entrance, 2.4, spot, side) && !m_Brain.GetSquad().IsMateWithin(m_Brain, spot, 1.5))
			{
				m_vInside = spot;
				m_vInsideWatch = entrance;
				m_iInsideLean = side;
				m_iInsideShot = 0;
				m_eInsideStance = FindInsideStance();
				m_bInsideOut = false;
				m_fInsideNext_ms = 0;
				m_fStepStart_ms = time;
				m_fStepEnd_ms = Math.Max(m_fStepEnd_ms, time + 8000);
				m_Body.m_eStance = ECharacterStance.STAND;
				m_Body.MoveTo(spot, EMovementType.RUN);
				m_Brain.Log(string.Format("they come in at %1, takes the edge at %2", entrance, spot));
			}
			else
			{
				m_Body.Stop();
				m_Body.m_eStance = ECharacterStance.CROUCH;
				m_Brain.Log(string.Format("they come in at %1, no edge near, goes low and fires there", entrance));
			}
		}

		if (m_Body.m_bMove && m_Brain.HasArrived())
			m_Body.Stop();

		m_sReason = "covers the opening they come through";
		if (time > m_fHoldPause_ms)
		{
			m_fHoldBurst_ms = time + Math.RandomFloat(500, 1100);
			if (m_Gun.IsMachineGun())
				m_fHoldBurst_ms += 1200;

			m_fHoldPause_ms = m_fHoldBurst_ms + Math.RandomFloat(500, 1100);
		}

		if (time < m_fHoldBurst_ms && m_Gun.HasAmmoToSpare())
		{
			m_sReason = "fires into the opening they come through";
			m_Gun.Shoot(entrance);
		}
		else
			m_Gun.Watch(entrance);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateInside(SLB_Contact contact)
	{
		// They come in: to the nearest edge from which he covers that opening, and rounds through it before they are there
		vector entrance;
		if (m_Brain.GetEntrance(entrance) && !(m_iInsideLean != 0 && m_Brain.HasArrived() && vector.Distance(entrance, m_vInsideWatch) < 1.5))
		{
			HoldEntrance(entrance);
			return;
		}

		// Nobody came through there: on to his place
		if (m_bTurned && !m_Brain.HasArrived())
			m_Body.MoveTo(m_vInside, EMovementType.RUN);

		m_bTurned = false;
		if (m_Brain.HasArrived())
		{
			m_Body.Stop();
			if (m_iInsideLean != 0)
			{
				UpdateInsideLean(contact);
				return;
			}

			m_Body.m_eStance = ECharacterStance.CROUCH;
		}

		if (!contact)
			return;

		if (contact.m_bVisible)
			m_Gun.Shoot(contact.GetAimPoint());
		else if (contact.GetAge() > 25 || !m_Gun.PreFire(contact, 12))
			m_Gun.Watch(m_vInsideWatch);
	}

	//------------------------------------------------------------------------------------------------
	override void OnStop()
	{
		Release();
		m_ePose = SLB_EArmPose.NONE;
		m_Body.m_ePose = SLB_EArmPose.NONE;
		m_Body.m_fLean = 0;
	}

	//------------------------------------------------------------------------------------------------
	protected void Go(float time)
	{
		SetStep(SLB_EDefend.GO, time, 8000);
		m_iPeeks = 0;
		m_iPeeksMax = Math.RandomInt(3, 6);
		m_iShotAt = 0;
		m_bAside = false;
		m_Body.m_fLean = 0;
		m_Body.m_ePose = SLB_EArmPose.NONE;
		m_Body.m_eStance = ECharacterStance.STAND;
		m_Body.MoveTo(m_vStand, EMovementType.RUN);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetStep(SLB_EDefend step, float time, float duration)
	{
		m_eStep = step;
		m_fStepStart_ms = time;
		m_fStepEnd_ms = time + duration;
	}

	//------------------------------------------------------------------------------------------------
	protected void Hide(float time, float duration, string reason, SLB_Contact contact)
	{
		SetStep(SLB_EDefend.HIDE, time, duration);
		m_sReason = reason;
		m_iLean = 0;
		m_Body.m_fLean = 0;
		m_Body.m_ePose = SLB_EArmPose.NONE;
		m_ePose = SLB_EArmPose.NONE;
		m_Body.m_eStance = ECharacterStance.CROUCH;
		if (vector.DistanceXZ(m_Brain.GetPosition(), m_vStand) > 0.4)
			m_Body.MoveTo(m_vStand, EMovementType.RUN);
		else
			m_Body.Stop();
	}

	//------------------------------------------------------------------------------------------------
	//! Only two things show him to anybody outside: his head beside the frame, or his weapon
	protected void Out(float time)
	{
		SLB_Contact contact = m_Brain.GetMain();
		bool known = contact && contact.GetAge() < CONTACT_AGE_S;
		m_iPeeks++;
		m_fBurstEnd_ms = 0;
		m_bSuppresses = false;
		m_iAmmo = m_Gun.GetAmmo();

		vector goal = m_Post.m_vPosition + m_Post.m_vDirection * 6 + "0 1.4 0";
		if (known)
			goal = GetOutside(m_Post.m_vPosition, contact);

		// He went somewhere else out there: the place beside the frame changes with him
		int side = m_iSide;
		vector spot;
		if (side == 0 || (!m_Brain.CanLeanTo(m_Brain.GetPosition(), goal, side) && !(vector.Distance(m_vLeanGoal, goal) < 2.5 && m_Brain.CanLeanTo(m_Brain.GetPosition(), m_vLeanGoal, side))))
		{
			if (!FindPlaceAt(FindStand(m_Post), goal, m_Post, spot, side))
			{
				LeaveWindow(time, contact, "no place beside this window");
				return;
			}

			m_iSide = side;
			if (vector.DistanceXZ(spot, m_Brain.GetPosition()) > 0.4)
			{
				m_vStand = spot;
				Hide(time, 700, "to the other side of the window", contact);
				return;
			}
		}

		m_iSide = side;
		if (m_iSide == 0)
		{
			if (known && TryBlind(time, contact))
				return;

			m_iUseless++;
			if (m_iUseless > 3)
				LeaveWindow(time, contact, "cannot fire over this sill");
			else
				Hide(time, Math.RandomFloat(500, 1000), "low behind the sill", contact);

			return;
		}

		m_iLean = m_iSide;
		m_Body.Stop();
		m_Body.m_eStance = ECharacterStance.STAND;
		m_Body.m_fLean = m_iLean;
		m_iLeans++;
		SetStep(SLB_EDefend.OUT, time, Math.RandomFloat(1500, 2400));
		if (m_Gun.IsMachineGun())
			m_fStepEnd_ms += 1500;

		m_sReason = "leans around the side of the window";
	}

	protected int m_iLeans;
	protected int m_iBlinds;

	//------------------------------------------------------------------------------------------------
	protected void LeaveWindow(float time, SLB_Contact contact, string why)
	{
		m_iUseless = 0;
		m_Brain.Log(string.Format("leaves the window: %1, leaned %2, blind %3", why, m_iLeans, m_iBlinds));

		// Another one, which is looked for in steps: not this one again
		if (contact && vector.Distance(contact.m_vPosition, m_Brain.GetPosition()) > FALL_BACK)
		{
			m_aNoWay.Insert(m_vStand);
			if (m_aNoWay.Count() > 4)
				m_aNoWay.RemoveOrdered(0);
		}
		else
		{
			m_fNoWindow_ms = time + 15000;
		}

		m_fNextSearch_ms = 0;
		Release();
	}

	protected static const float FALL_BACK = 12;	//!< So near to the house they are about to come in [m]

	//------------------------------------------------------------------------------------------------
	//! Where he was last, or the edge he went behind, and only when the bullets get out of the window
	protected float m_fNoWindow_ms;
	protected bool m_bWindowNext;	//!< The look for another window goes on in the next frame

	//------------------------------------------------------------------------------------------------
	//! A few windows in each frame. While m_bWindowNext is true nothing is decided yet.
	protected bool FindOtherWindow(notnull SLB_Contact contact)
	{
		if (!m_bWindowNext)
			m_iWindowFrom = 0;

		m_bInSteps = true;
		m_bGoesOn = false;
		string piece = "    other window";
		int measure = SLB_Perf.Start();
		bool found = FindWindow(contact, true, 2);
		SLB_Perf.Stop(piece, measure);
		m_bInSteps = false;
		m_bWindowNext = m_bGoesOn;
		m_bGoesOn = false;
		return found;
	}

	protected int m_iUseless;		//!< Looks in a row from which he could not see or shoot at the place

	//------------------------------------------------------------------------------------------------
	//! The same target for a few frames, to look for it takes some 20 traces
	protected bool FindSuppressTarget(notnull SLB_Contact contact, out vector target)
	{
		float time = SLB_Utils.GetTime();
		if (time >= m_fNextSuppress_ms || contact != m_SuppressFor || m_iLean != m_iSuppressLean)
		{
			m_fNextSuppress_ms = time + SUPPRESS_MS;
			m_SuppressFor = contact;
			m_iSuppressLean = m_iLean;
			vector found;
			m_bSuppress = SearchSuppressTarget(contact, found);
			m_vSuppress = found;
		}

		target = m_vSuppress;
		return m_bSuppress;
	}

	protected SLB_Contact m_SuppressFor;
	protected int m_iSuppressLean;
	protected vector m_vSuppress;
	protected bool m_bSuppress;
	protected float m_fNextSuppress_ms;
	protected static const float SUPPRESS_MS = 200;

	//------------------------------------------------------------------------------------------------
	//! A bush or a tree in front of him does not matter, only that the rounds get out of the house
	protected bool GetsOut(vector eye, vector goal)
	{
		return SLB_Utils.IsLineClear(eye, vector.Lerp(eye, goal, Math.Min(0.75, 12 / Math.Max(vector.Distance(eye, goal), 1))), m_Brain.GetEntity());
	}

	//------------------------------------------------------------------------------------------------
	protected bool SearchSuppressTarget(notnull SLB_Contact contact, out vector target)
	{
		vector eye = m_Brain.GetPosition() + Vector(0, SLB_Utils.GetEyeHeight(m_Body.m_eStance), 0);
		if (m_iLean != 0)
			eye += SLB_Utils.RightOf(SLB_Utils.DirectionXZ(eye, contact.m_vPosition)) * (m_iLean * SLB_Cover.LEAN_REACH) - "0 0.08 0";

		// He himself comes first, the rest is only looked for when that does not work
		target = contact.GetAimPoint();
		if (GetsOut(eye, target))
			return true;

		array<vector> targets = {};
		array<vector> places = {};
		m_Brain.FindLikelyPlaces(contact.m_vPosition, places);
		foreach (vector place : places)
		{
			if (vector.Distance(place, contact.m_vPosition) < 6)
				targets.Insert(place);
		}

		// Or one of the others he was told about
		foreach (SLB_Contact other : m_Brain.GetSquad().GetContacts())
		{
			if (other != contact && other.GetAge() < 8 && !SLB_Utils.IsIndoors(other.m_vPosition))
				targets.Insert(other.GetAimPoint());
		}

		foreach (vector goal : targets)
		{
			if (!GetsOut(eye, goal))
				continue;

			target = goal;
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool m_bHoleNext;
	protected float m_fNoBlind_ms = -10000;
	protected vector m_vBlindAim;	//!< Out of a hole of the window, zero: straight at him

	//------------------------------------------------------------------------------------------------
	//! \param inSteps the search for a hole in the window waits for the next call then, m_bHoleNext tells
	protected bool TryBlind(float time, notnull SLB_Contact contact, bool inSteps = false)
	{
		bool hole = m_bHoleNext;
		m_bHoleNext = false;
		if (time - m_fNoBlind_ms < 700 && time >= m_fNoBlind_ms)
			return false;

		float distance = vector.Distance(contact.m_vPosition, m_Brain.GetPosition());
		if (distance > 130 || contact.GetAge() > 20 || !m_Gun.HasAmmoToSpare() || !m_Body.IsStanceReached())
			return false;

		m_vBlindAim = vector.Zero;
		m_ePose = SLB_EArmPose.NONE;
		if (!hole)
		{
			m_ePose = m_Brain.FindBlindPose(contact.GetAimPoint());
			if (m_ePose == SLB_EArmPose.NONE && inSteps)
			{
				m_bHoleNext = true;
				return false;
			}
		}

		if (m_ePose == SLB_EArmPose.NONE)
			m_ePose = m_Brain.FindBlindHole(contact.GetAimPoint(), m_vBlindAim);

		if (m_ePose == SLB_EArmPose.NONE)
		{
			m_fNoBlind_ms = time;
			m_Brain.Log(string.Format("no blind fire out of the window: stance %1, post parapet %2, %3 m back", m_Body.m_eStance, m_Post.m_bHasParapet, vector.DistanceXZ(m_Brain.GetPosition(), m_Post.m_vPosition)) + ", " + m_Brain.m_sNoBlind);
			return false;
		}

		m_iBlinds++;
		SetStep(SLB_EDefend.BLIND, time, Math.RandomFloat(1600, 2800));
		m_Body.Stop();
		m_Body.m_ePose = m_ePose;
		m_sReason = "is shot at, only the weapon goes out of the window";
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		SLB_Contact contact = m_Brain.GetMain();
		if (m_eStep == SLB_EDefend.INSIDE)
		{
			UpdateInside(contact);
			return;
		}

		if (!m_Post)
			return;

		bool known = contact && contact.GetAge() < CONTACT_AGE_S;
		vector ahead = m_Post.m_vPosition + m_Post.m_vDirection * 25 + "0 1.2 0";
		if (known)
			ahead = contact.GetAimPoint();

		if (m_eStep == SLB_EDefend.GO)
		{
			if (contact && contact.m_bVisible)
				m_Gun.Shoot(contact.GetAimPoint());
			else
				m_Gun.Watch(ahead);

			if (vector.DistanceXZ(m_Brain.GetPosition(), m_vStand) > 0.5 && !m_Brain.HasArrived())
				return;

			m_Body.Stop();
			Hide(time, Math.RandomFloat(200, 600), "beside the window, out of sight", contact);
			return;
		}

		if (!known)
		{
			// Nobody known: a look around the frame, each time to another place where one sees far
			if (m_vLook != vector.Zero)
				ahead = m_vLook;

			m_Gun.Watch(ahead);
			m_sReason = "watches from beside the window";
			m_Body.m_ePose = SLB_EArmPose.NONE;
			if (time > m_fNextLook_ms)
			{
				m_iLean = m_iSide - m_iLean;
				m_Body.m_eStance = ECharacterStance.STAND;
				if (m_iSide == 0)
				{
					// Only the sill to hide behind: up for a look, and down again
					m_bLooks = !m_bLooks;
					if (!m_bLooks)
						m_Body.m_eStance = ECharacterStance.CROUCH;
				}

				if (!m_aViews.IsEmpty())
					m_vLook = m_aViews.GetRandomElement();

				// Longer out than back
				m_fNextLook_ms = time + Math.RandomFloat(900, 1800);
				if (m_iLean != 0 || m_bLooks)
					m_fNextLook_ms = time + Math.RandomFloat(3000, 5000);
			}

			m_Body.m_fLean = m_iLean;
			return;
		}

		// They are about to come in: behind the door they need he is worth more than here
		if (IsAtTheWall(contact))
		{
			m_Brain.Log(string.Format("falls back inside, they are at the house, leaned %1, blind %2", m_iLeans, m_iBlinds));
			m_fNoWindow_ms = time + 20000;
			m_fNextSearch_ms = 0;
			Release();
			return;
		}

		bool shotAt = m_Knowledge.m_fShotAt_ms > m_fStepStart_ms;
		switch (m_eStep)
		{
			case SLB_EDefend.BLIND:
				if (m_vBlindAim != vector.Zero)
					m_Gun.Shoot(m_vBlindAim, true);
				else
					m_Gun.Shoot(contact.GetAimPoint(), true);

				if (time > m_fStepEnd_ms || m_Gun.GetAmmo() == 0)
				{
					m_Brain.Log(string.Format("window blind fire over, %1 rounds, wait '%2'", m_Gun.m_iBlindShots, m_Gun.m_sWait));
					Hide(time, Math.RandomFloat(600, 1300), "back down", contact);
				}

				return;

			case SLB_EDefend.HIDE:
				UpdateHidden(time, contact);
				return;
		}

		if (m_Knowledge.m_fHit_ms > m_fStepStart_ms)
		{
			m_Post.m_fBadEnd_ms = time + 30000;
			m_iShotAt = 5;
			Hide(time, Math.RandomFloat(900, 1600), "was hit in this window", contact);
			return;
		}

		// Up in the window
		if (contact.m_bVisible)
		{
			m_sReason = "shoots out of the window";
			m_iUseless = 0;
			m_Gun.Shoot(contact.GetAimPoint());

			// Glass and window bars: through them
			if (m_Gun.m_sWait.StartsWith("something"))
				m_Gun.Force(700);

			if (m_fBurstEnd_ms == 0 && m_Gun.GetAmmo() < m_iAmmo)
			{
				m_fBurstEnd_ms = time + Math.RandomFloat(400, 900) + 300 * m_Brain.m_fNerve;
				if (m_Gun.IsMachineGun())
					m_fBurstEnd_ms += 1500;
			}
		}
		else
		{
			Suppress(contact, ahead);
		}

		if (m_Gun.GetAmmo() == 0)
			Hide(time, 500, "empty, down", contact);
		else if (shotAt && (m_Gun.GetAmmo() < m_iAmmo - 1 || time - m_fStepStart_ms > AIM_MS + 400 * m_Brain.m_fNerve))
		{
			m_iShotAt++;
			Hide(time, Math.RandomFloat(700, 1500), "was shot at in the window", contact);
		}
		else if ((m_fBurstEnd_ms > 0 && time > m_fBurstEnd_ms) || (time > Math.Max(m_fStepEnd_ms, m_fBurstEnd_ms) && !(contact.m_bVisible && m_fBurstEnd_ms == 0 && time - m_fStepStart_ms < LONGEST_MS)))
			Hide(time, Math.RandomFloat(500, 1200), "a burst and down again", contact);
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody walks up to the house in peace: the gunner does most of it, the others while it is fresh
	protected void Suppress(notnull SLB_Contact contact, vector ahead)
	{
		float age = SUPPRESS_AGE_S;
		if (m_Gun.IsMachineGun())
			age = SUPPRESS_AGE_GUNNER_S;

		vector target;
		if (contact.GetAge() < age && m_Gun.HasAmmoToSpare() && m_Body.IsStanceReached() && FindSuppressTarget(contact, target))
		{
			m_bSuppresses = true;
			m_iUseless = 0;
			m_sReason = "keeps him down out of the window";
			m_Gun.Shoot(target);
			return;
		}

		m_Gun.Watch(ahead);
	}

	//------------------------------------------------------------------------------------------------
	//! Where the line to him leaves the house. What stands before him out there is not the window's fault.
	protected vector GetOutside(vector stand, notnull SLB_Contact contact)
	{
		vector eye = stand + "0 1.5 0";
		vector aim = contact.GetAimPoint();
		return vector.Lerp(eye, aim, Math.Min(1, 6 / Math.Max(vector.Distance(eye, aim), 1)));
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsAtTheWall(notnull SLB_Contact contact)
	{
		return contact.GetAge() < 4 && vector.Distance(contact.m_vPosition, m_Brain.GetPosition()) < FALL_BACK;
	}

	//------------------------------------------------------------------------------------------------
	//! So many of them are out there right now
	protected int CountRifles()
	{
		int count;
		foreach (SLB_Contact contact : m_Brain.GetSquad().GetContacts())
		{
			if (contact.GetAge() < 5 && !SLB_Utils.IsIndoors(contact.m_vPosition))
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateHidden(float time, notnull SLB_Contact contact)
	{
		if (m_Body.m_bMove && vector.DistanceXZ(m_Brain.GetPosition(), m_vStand) < 0.3)
			m_Body.Stop();

		m_Gun.Watch(contact.GetAimPoint());
		if (time < m_fStepEnd_ms || m_Brain.IsReloading())
			return;

		bool pinned = m_Knowledge.IsShotAt(2) || m_Knowledge.m_fSuppression > 0.5;

		// Low behind the sill with the weapon over it: every other time anyway, nearly always when they shoot at him
		float blind = 0.4;
		if (pinned || CountRifles() > 1)
			blind = 0.7;

		if (m_bHoleNext)
			blind = 1;

		if (!m_bWindowNext)
		{
			int measure = SLB_Perf.Start();
			bool fires = Math.RandomFloat01() < blind && TryBlind(time, contact, true);
			SLB_Perf.Stop("    window blind", measure);
			if (fires)
				return;
		}

		// The rest in the next frame, one search is enough for this one
		if (m_bHoleNext || m_fNoBlind_ms == time)
			return;

		// They know this window by now, or they are on another side of the house
		bool wrong = vector.Dot(m_Post.m_vDirection, SLB_Utils.DirectionXZ(m_Post.m_vPosition, contact.m_vPosition)) < 0.3;
		if (!m_bWindowNext && !m_bSuppresses && m_fBurstEnd_ms == 0)
			m_iUseless++;

		if (m_iUseless > 1)
			wrong = true;

		if ((m_bWindowNext || wrong || m_iShotAt > 1 || m_iPeeks >= m_iPeeksMax) && FindOtherWindow(contact))
		{
			m_sReason = "takes another window";
			m_Brain.Log("takes another window, shot at here " + m_iShotAt);
			m_iUseless = 0;
			Go(time);
			return;
		}

		if (m_bWindowNext)
			return;

		// No window shows him anything: inside, behind the door they will come through, he is worth more
		if (m_iUseless > 1)
		{
			m_iUseless = 0;
			m_Brain.Log("sees nobody from any window, guards the inside");
			m_fNoWindow_ms = time + 8000;
			m_fNextSearch_ms = 0;
			Release();
			return;
		}

		if (m_iPeeks >= m_iPeeksMax)
			m_iPeeks = 0;

		Out(time);
	}
}
