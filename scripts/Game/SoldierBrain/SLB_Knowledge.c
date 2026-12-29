//! What a soldier believes about one enemy. This can be wrong: a heard shot only gives a rough area.
class SLB_Contact : Managed
{
	IEntity m_Enemy;
	vector m_vPosition;			//!< Where he believes the enemy stands
	float m_fLastInfo_ms;
	float m_fFirst_ms;
	float m_fLastSeen_ms = -1;	//!< Never seen when negative
	bool m_bVisible;			//!< He sees him at this moment
	bool m_bNoticed;		//!< Seen without knowing who it is
	bool m_bTold;				//!< He knows this place from a mate, not from his own eyes
	bool m_bCanHurt;			//!< From there the enemy can hit him where he is now
	float m_fNextLine_ms;
	float m_fGlimpse_ms;		//!< Since when he is in plain view nearby
	float m_fRadius = 1.5;		//!< How large the suspected area is [m]
	protected bool m_bIndoors;
	protected vector m_vIndoorsChecked;

	protected float m_fBearingError;
	protected float m_fRangeError;
	protected float m_fLastRefined_ms;

	protected static const float BEARING_ERROR = 10;		//!< [deg]
	protected static const float RANGE_ERROR = 0.25;
	protected static const float REFINE_INTERVAL_MS = 3000;
	protected static const float REFINE_FACTOR = 0.8;
	protected static const float SEEN_BETTER_THAN_HEARD_S = 5;

	//------------------------------------------------------------------------------------------------
	void SLB_Contact(IEntity enemy)
	{
		m_Enemy = enemy;
		m_fFirst_ms = SLB_Utils.GetTime();
		m_fBearingError = Math.RandomFloat(-1, 1) * BEARING_ERROR;
		m_fRangeError = Math.RandomFloat(-1, 1) * RANGE_ERROR;
	}

	//------------------------------------------------------------------------------------------------
	//! Seconds since he saw or heard anything of him
	float GetAge()
	{
		// They are after him: he does not fade because it is quiet for a while
		if (m_bHeld)
			return Math.Min(GetTrueAge(), HELD_AGE);

		return GetTrueAge();
	}

	bool m_bHeld;
	vector m_vChecked;			//!< Somebody looked there and it was empty
	protected static const float HELD_AGE = 40;

	//------------------------------------------------------------------------------------------------
	float GetTrueAge()
	{
		return (SLB_Utils.GetTime() - m_fLastInfo_ms) * 0.001;
	}

	//------------------------------------------------------------------------------------------------
	float GetSeenAge()
	{
		if (m_fLastSeen_ms < 0)
			return float.MAX;

		return (SLB_Utils.GetTime() - m_fLastSeen_ms) * 0.001;
	}

	//------------------------------------------------------------------------------------------------
	bool WasSeenWithin(float seconds)
	{
		return GetSeenAge() < seconds;
	}

	//------------------------------------------------------------------------------------------------
	bool IsIndoors()
	{
		if (m_vIndoorsChecked == vector.Zero || vector.Distance(m_vPosition, m_vIndoorsChecked) > 0.75)
		{
			m_bIndoors = SLB_Utils.IsIndoors(m_vPosition);
			m_vIndoorsChecked = m_vPosition;
		}

		return m_bIndoors;
	}

	//------------------------------------------------------------------------------------------------
	//! The squad keeps the best that any of its men knows
	void Merge(notnull SLB_Contact other)
	{
		if (other.m_fLastSeen_ms > m_fLastSeen_ms || (GetSeenAge() > SEEN_BETTER_THAN_HEARD_S && other.m_fLastInfo_ms > m_fLastInfo_ms + 1500))
		{
			m_vPosition = other.m_vPosition;
			m_fRadius = other.m_fRadius;
		}

		m_fLastSeen_ms = Math.Max(m_fLastSeen_ms, other.m_fLastSeen_ms);
		m_fLastInfo_ms = Math.Max(m_fLastInfo_ms, other.m_fLastInfo_ms);
	}

	//------------------------------------------------------------------------------------------------
	//! Seconds since anything happened, including the moment he learned of him
	float GetQuietTime()
	{
		return Math.Min(GetAge(), (SLB_Utils.GetTime() - m_fFirst_ms) * 0.001);
	}

	//------------------------------------------------------------------------------------------------
	//! Where to aim: the middle of the body when he sees him, chest height otherwise
	vector GetAimPoint()
	{
		if (m_bVisible && m_Enemy)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(m_Enemy);
			if (character && character.GetCharacterController())
				return m_Enemy.GetOrigin() + Vector(0, 0.75 * SLB_Utils.GetEyeHeight(character.GetCharacterController().GetStance()), 0);
		}

		return m_vPosition + "0 1.1 0";
	}

	//------------------------------------------------------------------------------------------------
	void OnSeen(vector position)
	{
		m_vPosition = position;
		m_bTold = false;
		m_fRadius = 1.5;
		m_fLastSeen_ms = SLB_Utils.GetTime();
		m_fLastInfo_ms = m_fLastSeen_ms;
	}

	//------------------------------------------------------------------------------------------------
	//! Steps behind a wall tell that somebody is there and roughly where. Listening longer does not show him any better.
	void OnSteps(vector source)
	{
		float time = SLB_Utils.GetTime();
		if (GetSeenAge() < SEEN_BETTER_THAN_HEARD_S || time < m_fNextSteps_ms)
			return;

		m_fNextSteps_ms = time + Math.RandomFloat(3000, 5000);
		m_fLastInfo_ms = time;

		// Still about where he believes him to be: no news
		if (vector.Distance(source, m_vPosition) < STEPS_ERROR)
			return;

		vector place = source + SLB_Utils.RotateY(vector.Forward, Math.RandomFloat(0, 360)) * Math.RandomFloat(1.5, STEPS_ERROR);
		m_vPosition = Vector(place[0], source[1], place[2]);
		m_fRadius = STEPS_ERROR;
	}

	protected static const float STEPS_ERROR = 4;
	protected float m_fNextSteps_ms;
	protected vector m_vHeardFrom;
	protected float m_fEstimated_ms = -100000;
	protected static const float ESTIMATE_MS = 400;

	//------------------------------------------------------------------------------------------------
	//! Every further shot from the same place makes the estimate a little better
	void OnHeard(vector listener, vector source)
	{
		float time = SLB_Utils.GetTime();
		m_fLastInfo_ms = time;
		if (GetSeenAge() < SEEN_BETTER_THAN_HEARD_S)
			return;

		// He has moved: listening starts again
		if (vector.Distance(source, m_vHeardFrom) > 3)
		{
			m_vHeardFrom = source;
			m_fBearingError = Math.RandomFloat(-1, 1) * BEARING_ERROR;
			m_fRangeError = Math.RandomFloat(-1, 1) * RANGE_ERROR;
			m_fLastRefined_ms = time;
		}
		else if (time - m_fLastRefined_ms > REFINE_INTERVAL_MS)
		{
			m_fBearingError *= REFINE_FACTOR;
			m_fRangeError *= REFINE_FACTOR;
			m_fLastRefined_ms = time;
		}
		else if (time - m_fEstimated_ms < ESTIMATE_MS)
		{
			// One more shot of the same burst: he knows no more than a moment ago
			return;
		}

		m_fEstimated_ms = time;
		vector offset = source - listener;
		m_fRadius = Math.Clamp(offset.Length() * 0.05, 2, 12);
		vector estimate = listener + SLB_Utils.RotateY(offset, m_fBearingError) * (1 + m_fRangeError);
		float above = Math.Max(0, source[1] - SLB_Utils.SnapToGround(source)[1]);
		m_vPosition = SLB_Utils.SnapToGround(estimate) + Vector(0, Math.Max(0, above - 1.4), 0);
	}
}

//! Everything he knows about the fight. Decisions only use this, never the world itself.
class SLB_Knowledge : Managed
{
	ref array<ref SLB_Contact> m_aContacts = {};
	float m_fShotAt_ms = -100000;	//!< Last time a bullet came close
	vector m_vShotFrom;				//!< Where that one was fired
	float m_fSuppression;			//!< 0..1
	IEntity m_Grenade;
	IEntity m_Honking;			//!< A vehicle of his own side which wants to pass
	float m_fHonk_ms;
	float m_fHit_ms = -100000;		//!< Last time he was hurt
	float m_fHealth = 1;

	protected SCR_AIUtilityComponent m_Utility;
	protected IEntity m_Self;

	// The base game makes men under fire nearly blind (0.4), which is why they never shot back
	protected static const float PERCEPTION_CALM = 2.5;
	protected static const float PERCEPTION_ALERT = 4;
	protected static const float PERCEPTION_SUPPRESSED = 0.5;
	protected static const float VISIBLE_S = 0.5;
	protected static const float FORGET_S = 180;
	protected static const float LINE_INTERVAL_MS = 400;
	protected static const float HURT_INFO_S = 25;
	protected static const float FOOTSTEP_DISTANCE = 18;
	protected static const float FOOTSTEP_SPEED = 1.8;
	protected static const float WALK_SPEED = 0.9;
	protected static const float WALK_DISTANCE = 9;

	// The eyes of the base game can miss a man in the same room for seconds
	protected static const float NEAR_EYES = 15;
	protected static const float NEAR_EYES_COS = 0.2;
	protected static const float NEAR_EYES_MS = 250;		//!< Nobody reacts at once

	//------------------------------------------------------------------------------------------------
	void SLB_Knowledge(notnull SCR_AIUtilityComponent utility)
	{
		m_Utility = utility;
		m_Self = utility.m_OwnerEntity;
	}

	//------------------------------------------------------------------------------------------------
	SLB_Contact Find(IEntity enemy)
	{
		foreach (SLB_Contact contact : m_aContacts)
		{
			if (contact.m_Enemy == enemy)
				return contact;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	SLB_Contact FindOrCreate(notnull IEntity enemy)
	{
		SLB_Contact contact = Find(enemy);
		if (contact)
			return contact;

		contact = new SLB_Contact(enemy);
		m_aContacts.Insert(contact);
		return contact;
	}

	//------------------------------------------------------------------------------------------------
	void Forget(SLB_Contact contact)
	{
		m_aContacts.RemoveItem(contact);
	}

	//------------------------------------------------------------------------------------------------
	bool IsShotAt(float seconds)
	{
		return SLB_Utils.GetTime() - m_fShotAt_ms < seconds * 1000;
	}

	//------------------------------------------------------------------------------------------------
	//! A mate calls out where he sees somebody
	void OnTold(notnull SLB_Contact other)
	{
		SLB_Contact contact = Find(other.m_Enemy);
		if (contact && (contact.m_bVisible || contact.m_fLastSeen_ms >= other.m_fLastSeen_ms))
			return;

		if (!contact)
			contact = FindOrCreate(other.m_Enemy);

		contact.m_vPosition = other.m_vPosition;
		contact.m_fRadius = other.m_fRadius;
		contact.m_fLastSeen_ms = other.m_fLastSeen_ms;
		contact.m_fLastInfo_ms = Math.Max(contact.m_fLastInfo_ms, other.m_fLastSeen_ms);
		contact.m_bTold = true;
	}

	//------------------------------------------------------------------------------------------------
	void OnShot(notnull IEntity shooter, vector position, bool close)
	{
		if (close)
		{
			m_fShotAt_ms = SLB_Utils.GetTime();
			m_vShotFrom = position;
		}

		FindOrCreate(shooter).OnHeard(m_Self.GetOrigin(), position);
	}

	//------------------------------------------------------------------------------------------------
	//! Near, in front of him, and nothing in between
	protected bool IsInView(notnull IEntity enemy)
	{
		ChimeraCharacter me = ChimeraCharacter.Cast(m_Self);
		ChimeraCharacter other = ChimeraCharacter.Cast(enemy);
		if (!me || !other || vector.Distance(me.GetOrigin(), other.GetOrigin()) > NEAR_EYES)
			return false;

		vector eye = me.GetOrigin() + Vector(0, SLB_Utils.GetEyeHeight(me.GetCharacterController().GetStance()), 0);
		vector chest = other.GetOrigin() + Vector(0, 0.75 * SLB_Utils.GetEyeHeight(other.GetCharacterController().GetStance()), 0);
		if (vector.Dot(SLB_Utils.DirectionXZ(eye, chest), SLB_Utils.DirectionXZ(vector.Zero, me.VectorToParent(vector.Forward))) < NEAR_EYES_COS)
			return false;

		return SLB_Utils.IsLineClear(eye, vector.Lerp(eye, chest, 0.92), me);
	}

	//------------------------------------------------------------------------------------------------
	void Update()
	{
		float time = SLB_Utils.GetTime();
		m_fSuppression = m_Utility.m_ThreatSystem.GetSuppressionMeasure();
		if (m_Utility.m_SLB_Brain)
			m_fSuppression = Math.Clamp(m_fSuppression * SLB_Experience.GetFelt(m_Utility.m_SLB_Brain.GetExperience()), 0, 1);

		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(m_Self);
		if (damage)
		{
			// Bleeding goes slowly, a hit does not
			float health = damage.GetHealthScaled();
			if (health < m_fHealth - 0.04)
			{
				m_fHit_ms = time;
				m_fShotAt_ms = time;
			}

			m_fHealth = health;
		}

		float factor = PERCEPTION_CALM;
		if (!m_aContacts.IsEmpty())
			factor = PERCEPTION_ALERT * (1 - PERCEPTION_SUPPRESSED * m_fSuppression);

		m_Utility.m_PerceptionComponent.SetPerceptionFactor(factor);
		foreach (SLB_Contact contact : m_aContacts)
			contact.m_bVisible = false;

		m_aTargets.Clear();
		m_Utility.m_PerceptionComponent.GetTargetsList(m_aTargets, ETargetCategory.ENEMY);
		foreach (BaseTarget target : m_aTargets)
		{
			if (!target || !target.GetTargetEntity() || !SLB_Utils.IsAlive(target.GetTargetEntity()))
				continue;

			// Known to be near, so he is looked for below
			if (target.GetTimeSinceSeen() > VISIBLE_S)
			{
				if (vector.Distance(target.GetTargetEntity().GetOrigin(), m_Self.GetOrigin()) < NEAR_EYES && !Find(target.GetTargetEntity()) && IsInView(target.GetTargetEntity()))
					FindOrCreate(target.GetTargetEntity()).m_vPosition = target.GetTargetEntity().GetOrigin();

				continue;
			}

			SLB_Contact contact = FindOrCreate(target.GetTargetEntity());
			contact.OnSeen(target.GetTargetEntity().GetOrigin());
			contact.m_bVisible = true;
		}

		NoticeUnclear();
		vector me = m_Self.GetOrigin();
		float eye = 1;
		ChimeraCharacter character = ChimeraCharacter.Cast(m_Self);
		if (character)
			eye = SLB_Utils.GetEyeHeight(character.GetCharacterController().GetStance());

		for (int i = m_aContacts.Count() - 1; i >= 0; i--)
		{
			SLB_Contact known = m_aContacts[i];
			if (!known.m_Enemy || !SLB_Utils.IsAlive(known.m_Enemy) || known.GetAge() > FORGET_S)
			{
				m_aContacts.RemoveOrdered(i);
				continue;
			}

			if (!known.m_bVisible)
			{
				if (!IsInView(known.m_Enemy))
					known.m_fGlimpse_ms = 0;
				else if (known.m_fGlimpse_ms == 0)
					known.m_fGlimpse_ms = time;
				else if (time - known.m_fGlimpse_ms > NEAR_EYES_MS)
				{
					known.OnSeen(known.m_Enemy.GetOrigin());
					known.m_bVisible = true;
				}
			}

			// Steps behind the wall
			if (!known.m_bVisible && vector.Distance(known.m_Enemy.GetOrigin(), me) < FOOTSTEP_DISTANCE)
			{
				ChimeraCharacter other = ChimeraCharacter.Cast(known.m_Enemy);
				float speed;
				if (other)
					speed = other.GetCharacterController().GetVelocity().Length();

				// In a stairwell or in the next room even somebody who walks is heard
				if (speed > FOOTSTEP_SPEED || (speed > WALK_SPEED && vector.Distance(known.m_Enemy.GetOrigin(), me) < WALK_DISTANCE && SLB_Utils.IsIndoors(known.m_Enemy.GetOrigin())))
					known.OnSteps(known.m_Enemy.GetOrigin());
			}

			if (time < known.m_fNextLine_ms)
				continue;

			known.m_fNextLine_ms = time + LINE_INTERVAL_MS;
			vector enemyEye = known.m_vPosition + "0 1.5 0";
			known.m_bCanHurt = known.m_bVisible;
			if (!known.m_bCanHurt && known.GetAge() < HURT_INFO_S)
				known.m_bCanHurt = SLB_Utils.IsLineClear(enemyEye, me + Vector(0, 0.6 * eye, 0), m_Self) || SLB_Utils.IsLineClear(enemyEye, me + Vector(0, eye, 0), m_Self);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody is over there, he cannot tell yet who it is. The base game stops a patrol for that and waits.
	//! Here it is a place to be careful about, roughly known, like a shot he heard.
	protected void NoticeUnclear()
	{
		m_aTargets.Clear();
		m_Utility.m_PerceptionComponent.GetTargetsList(m_aTargets, ETargetCategory.DETECTED);
		foreach (BaseTarget target : m_aTargets)
		{
			if (!target || !target.GetTargetEntity() || target.GetTimeSinceDetected() > 2)
				continue;

			// Mostly it is somebody he knows about already
			SLB_Contact contact = Find(target.GetTargetEntity());
			if (contact && contact.GetAge() < 4)
				continue;

			if (!SLB_Utils.IsAlive(target.GetTargetEntity()) || !IsHostile(target.GetTargetEntity()))
				continue;

			if (!contact)
				contact = FindOrCreate(target.GetTargetEntity());

			contact.OnHeard(m_Self.GetOrigin(), target.GetLastDetectedPosition());
			contact.m_bNoticed = true;
		}
	}

	protected FactionAffiliationComponent m_Affiliation;
	protected ref array<BaseTarget> m_aTargets = {};

	//------------------------------------------------------------------------------------------------
	protected bool IsHostile(notnull IEntity other)
	{
		if (!m_Affiliation)
			m_Affiliation = FactionAffiliationComponent.Cast(m_Self.FindComponent(FactionAffiliationComponent));

		FactionAffiliationComponent his = FactionAffiliationComponent.Cast(other.FindComponent(FactionAffiliationComponent));
		return m_Affiliation && his && m_Affiliation.GetAffiliatedFaction() && his.GetAffiliatedFaction() && m_Affiliation.GetAffiliatedFaction().IsFactionEnemy(his.GetAffiliatedFaction());
	}

	//------------------------------------------------------------------------------------------------
	//! The one enemy who matters most now: whom he sees, then who can hit him, then the freshest and nearest.
	//! Somebody who is only heard on another floor comes last.
	SLB_Contact GetMain()
	{
		SLB_Contact best;
		float bestScore = -float.MAX;
		vector me = m_Self.GetOrigin();
		foreach (SLB_Contact contact : m_aContacts)
		{
			float score = -0.05 * vector.Distance(me, contact.m_vPosition) - 0.2 * Math.Min(contact.GetAge(), 60);
			if (contact.m_bVisible)
				score += 100;

			if (contact.m_bCanHurt)
				score += 40;

			if (Math.AbsFloat(contact.m_vPosition[1] - me[1]) > 2 && !contact.m_bCanHurt)
				score -= 10;

			if (score <= bestScore)
				continue;

			best = contact;
			bestScore = score;
		}

		return best;
	}
}

// The senses of the base game report to the brain instead of starting reactions of their own

modded class SCR_AIConfigComponent
{
	protected static const float SLB_AUDIBLE = 500;
	protected static const float SLB_AUDIBLE_SUPPRESSED = 100;
	protected static const float SLB_CLOSE = 6;		//!< A bullet this near is meant for him [m]

	//------------------------------------------------------------------------------------------------
	override bool PerformDangerReaction(SCR_AIUtilityComponent utility, AIDangerEvent dangerEvent, int dangerEventCount)
	{
		if (utility && utility.m_SLB_Brain)
			SLB_Report(utility, dangerEvent);

		return super.PerformDangerReaction(utility, dangerEvent, dangerEventCount);
	}

	//------------------------------------------------------------------------------------------------
	protected void SLB_Report(notnull SCR_AIUtilityComponent utility, AIDangerEvent dangerEvent)
	{
		if (!dangerEvent)
			return;

		if (dangerEvent.GetDangerType() == EAIDangerEventType.Danger_GrenadeLanding)
		{
			IEntity grenade = dangerEvent.GetObject();
			IEntity known = utility.m_SLB_Brain.GetKnowledge().m_Grenade;
			if (!grenade || known == grenade)
				return;

			// Two of them: the one beside him counts, not the last one he heard
			if (!known || vector.Distance(grenade.GetOrigin(), utility.m_SLB_Brain.GetPosition()) < vector.Distance(known.GetOrigin(), utility.m_SLB_Brain.GetPosition()))
			{
				utility.m_SLB_Brain.GetKnowledge().m_Grenade = grenade;
				utility.m_SLB_Brain.Log(string.Format("a grenade lands at %1, %2 m from him at %3, thrown by the own squad %4", grenade.GetOrigin(), vector.Distance(grenade.GetOrigin(), utility.m_SLB_Brain.GetPosition()), utility.m_SLB_Brain.GetPosition(), utility.m_SLB_Brain.GetSquad() && utility.m_SLB_Brain.GetSquad().IsOwnGrenade(grenade)));
			}
			return;
		}

		if (dangerEvent.GetDangerType() == EAIDangerEventType.Danger_VehicleHorn)
		{
			IEntity vehicle = dangerEvent.GetVictim();
			SCR_ChimeraAIAgent listener = SCR_ChimeraAIAgent.Cast(utility.GetOwner());
			if (vehicle && listener && utility.m_OwnerEntity.GetRootParent() != vehicle && !listener.IsPerceivedEnemy(vehicle))
			{
				utility.m_SLB_Brain.GetKnowledge().m_Honking = vehicle;
				utility.m_SLB_Brain.GetKnowledge().m_fHonk_ms = SLB_Utils.GetTime();
			}
			return;
		}

		AIDangerEventWeaponFire fire = AIDangerEventWeaponFire.Cast(dangerEvent);
		if (!fire || !fire.GetInstigatorEntity())
			return;

		// Every shot comes here once for each man. Whoever is on his list was an enemy a moment ago.
		SLB_Knowledge knowledge = utility.m_SLB_Brain.GetKnowledge();
		if (!knowledge.Find(fire.GetInstigatorEntity()))
		{
			SCR_ChimeraAIAgent agent = SCR_ChimeraAIAgent.Cast(utility.GetOwner());
			if (!agent || !agent.IsEnemy(fire.GetInstigatorEntity()))
				return;
		}

		vector me = utility.m_OwnerEntity.GetOrigin() + "0 1 0";
		vector offset = me - fire.GetPosition();
		float ahead = vector.Dot(offset, fire.GetDirection());
		bool close = ahead > 0 && (offset - fire.GetDirection() * ahead).Length() < SLB_CLOSE;
		float audible = SLB_AUDIBLE;
		if (fire.IsSuppressed())
			audible = SLB_AUDIBLE_SUPPRESSED;

		if (close || offset.Length() < audible)
			knowledge.OnShot(fire.GetInstigatorEntity(), fire.GetPosition(), close);
	}
}
