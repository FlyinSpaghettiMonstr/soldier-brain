//! Where to look for somebody at one place, and until when that answer holds
class SLB_SeenPoint : Managed
{
	vector m_vFor;
	vector m_vFrom;
	vector m_vPoint;
	bool m_bFound;
	float m_fEnd_ms;
}

//! One soldier. He senses, picks one decision and sticks to it. Nothing else gives orders to his body.
class SLB_Brain : Managed
{
	protected SCR_AIUtilityComponent m_Utility;
	protected SCR_CharacterControllerComponent m_Controller;
	protected IEntity m_Self;
	protected ref SLB_Body m_Body;
	protected ref SLB_Knowledge m_Knowledge;
	protected ref SLB_Gun m_Gun;
	protected ref array<ref SLB_Decision> m_aDecisions = {};
	protected SLB_Decision m_Current;
	protected ref SLB_FightFromCover m_FightFromCover;
	protected SLB_Contact m_Main;
	protected ref SLB_Cover m_Cover;
	protected SLB_Squad m_Squad;
	protected ref SLB_MoveUp m_MoveUp;
	protected SLB_ETaskType m_eTask;
	protected vector m_vTask;
	protected vector m_vTaskWatch;
	protected int m_iDoorLean;
	protected SLB_EArmPose m_eBlindPose;
	protected vector m_vBlindTarget;
	protected float m_fBlindEnd_ms;
	protected ref SCR_AIThrowGrenadeToBehavior m_Throw;
	protected SLB_EArmPose m_eThrowPose;
	protected bool m_bThrown;
	protected float m_fThrowStart_ms;
	protected ref SLB_GrenadeWatch m_GrenadeWatch;
	protected float m_fNextRifle_ms;
	int m_iNumber;
	bool m_bStairs;				//!< The squad goes to another floor
	bool m_bPush;				//!< Contact was made, now they do not stop any more
	string m_sRole;				//!< What he does for the squad right now
	float m_fNerve;				//!< 0.2: careful, 1: bold. Everybody is a little different.
	protected vector m_vCornerDone;
	protected float m_fCornerDone_ms = -100000;
	protected vector m_vSuppress;
	protected float m_fSuppressEnd_ms;
	protected float m_fUseful_ms;	//!< Last time he moved, fired or had nobody to fight
	protected int m_iUsefulAmmo;
	protected vector m_vAside;
	protected float m_fAsideEnd_ms;
	protected int m_iAsideTurn = 1;

	protected static const float USELESS_MS = 2500;
	protected static const float CORNER_DONE_MS = 8000;
	protected static const float WEAPON_UP_DISTANCE = 25;
	protected static const float USELESS_DISTANCE = 12;
	protected static const float ASIDE_MS = 1200;

	protected float m_fNextSense_ms;
	protected float m_fNextThink_ms;

	// Places which turned out to be useless
	protected vector m_vBadCover;
	protected float m_fBadCoverEnd_ms;

	// Is he really getting anywhere?
	protected vector m_vProgress;
	protected float m_fProgress_ms;


	protected vector m_vWatch;
	protected vector m_vFacing;		//!< Where trouble is expected
	protected float m_fNextWatch_ms;

	bool m_bDebug;
	protected ref DebugTextWorldSpace m_Text;
	protected ref array<ref Shape> m_aShapes = {};
	protected ref array<vector> m_aConsidered = {};
	protected ref array<IEntity> m_aCoverObjects = {};
	protected float m_fNextDraw_ms;

	protected static const float SENSE_MS = 100;
	protected static const float THINK_MS = 200;
	protected static const int THINK_FRAME_MS = 4;	//!< For all men together in one frame
	protected static float s_fThink_ms;
	protected static int s_iThought;
	protected static const float SWITCH_MARGIN = 3;

	protected static const float COVER_ARRIVAL = 0.65;
	protected static const float COVER_REACH = 24;
	protected static const float COVER_BEHIND = 2.5;
	protected static const float COVER_BODY = 0.45;
	protected static const float COVER_OBJECT_HEIGHT = 0.6;
	protected static const int COVER_OBJECTS_MAX = 60;
	protected static const float COVER_THREAT_MIN = 6;
	protected static const float COVER_SCORE_MAX = 6.7;
	protected static const float COVER_DISTANCE_WEIGHT = 0.25;
	protected static const float COVER_EXPOSURE_WEIGHT = 0.15;
	protected static const float COVER_OTHER_ENEMY = 3;
	protected static const float COVER_BAD_MS = 12000;
	protected static const int COVER_TRACES_MAX = 500;

	//------------------------------------------------------------------------------------------------
	void SLB_Brain(notnull SCR_AIUtilityComponent utility, notnull SCR_CharacterControllerComponent controller, AICharacterMovementComponent movement)
	{
		m_Utility = utility;
		m_Controller = controller;
		m_Self = utility.m_OwnerEntity;
		m_fNerve = Math.RandomFloat(0.2, 1);
		m_vFacing = m_Self.VectorToParent(vector.Forward);
		m_Body = new SLB_Body(utility, controller, movement);
		m_Knowledge = new SLB_Knowledge(utility);
		m_Gun = new SLB_Gun(this, utility, controller);
		m_FightFromCover = new SLB_FightFromCover(this);
		m_aDecisions.Insert(new SLB_EscapeGrenade(this));
		m_aDecisions.Insert(new SLB_WaitForBang(this));
		m_aDecisions.Insert(new SLB_Hurt(this));
		m_aDecisions.Insert(new SLB_PeekCorner(this));
		m_aDecisions.Insert(new SLB_LeanOut(this));
		m_aDecisions.Insert(new SLB_Reload(this));
		m_aDecisions.Insert(new SLB_DoTask(this));
		m_aDecisions.Insert(new SLB_Frag(this));
		m_aDecisions.Insert(new SLB_WindowFrag(this));
		m_aDecisions.Insert(new SLB_WindowBlind(this));
		m_aDecisions.Insert(new SLB_RushReload(this));
		m_aDecisions.Insert(new SLB_Bound(this));
		m_aDecisions.Insert(new SLB_Withdraw(this));
		m_aDecisions.Insert(new SLB_FireBase(this));
		m_StairGuard = new SLB_StairGuard(this);
		m_aDecisions.Insert(m_StairGuard);
		m_aDecisions.Insert(new SLB_RoofMan(this));
		m_aDecisions.Insert(new SLB_Defend(this));
		m_aDecisions.Insert(new SLB_ManHouse(this));
		m_aDecisions.Insert(new SLB_GiveWay(this));
		m_aDecisions.Insert(new SLB_BringAmmo(this));
		m_aDecisions.Insert(new SLB_GetToCover(this));
		m_aDecisions.Insert(m_FightFromCover);
		m_aDecisions.Insert(new SLB_FightInOpen(this));
		m_MoveUp = new SLB_MoveUp(this);
		m_aDecisions.Insert(m_MoveUp);
		m_aDecisions.Insert(new SLB_Hold(this));
		SortDecisions();
		SCR_AIGroup group = SCR_AIGroup.Cast(utility.GetAIAgent().GetParentGroup());
		if (!group)
			return;

		m_Squad = group.SLB_GetSquad();
		m_Squad.Join(this);
		m_iNumber = m_Squad.GetSoldiers().Count();
	}

	//------------------------------------------------------------------------------------------------
	//! What can matter most is asked first, so most of the others need not be asked at all
	protected void SortDecisions()
	{
		array<ref SLB_Decision> sorted = {};
		foreach (SLB_Decision decision : m_aDecisions)
		{
			int at = sorted.Count();
			while (at > 0 && sorted[at - 1].GetHighest() < decision.GetHighest())
			{
				at--;
			}

			sorted.InsertAt(decision, at);
		}

		m_aDecisions = sorted;
	}

	//------------------------------------------------------------------------------------------------
	void ~SLB_Brain()
	{
		if (m_Squad)
			m_Squad.Leave(this);
	}

	SLB_Squad GetSquad() { return m_Squad; }

	protected ref SLB_StairGuard m_StairGuard;
	bool m_bOnRoof;				//!< No way down for him
	vector m_vStartStair;		//!< The garrison put him at the top of this flight

	//------------------------------------------------------------------------------------------------
	//! The flight he holds right now, also while he throws or reloads there
	SLB_Stair GetStair()
	{
		SLB_Stair stair = m_StairGuard.GetStair();
		if (!stair || stair.m_Guard != this || vector.Distance(GetPosition(), stair.m_vTop) > 16)
			return null;

		return stair;
	}

	SLB_StairGuard GetStairGuard() { return m_StairGuard; }

	//------------------------------------------------------------------------------------------------
	SLB_EExperience GetExperience()
	{
		if (m_Squad)
			return m_Squad.m_eExperience;

		return SLB_EExperience.REGULAR;
	}

	//------------------------------------------------------------------------------------------------
	// Over open ground: who goes next is the group's choice, where to is his own

	int m_iElement;
	vector m_vWindowSide;	//!< Where the window looks to at which he is
	protected bool m_bBound;
	protected vector m_vBoundEnemy;
	protected float m_fBoundFinal;
	protected float m_fBound_ms = -100000;

	bool HasBound() { return m_bBound; }
	vector GetBoundEnemy() { return m_vBoundEnemy; }
	float GetBoundFinal() { return m_fBoundFinal; }
	float GetBoundAge() { return (SLB_Utils.GetTime() - m_fBound_ms) * 0.001; }

	//------------------------------------------------------------------------------------------------
	void OrderBound(vector enemy, float final)
	{
		m_bBound = true;
		m_vBoundEnemy = enemy;
		m_fBoundFinal = final;
		m_fBound_ms = SLB_Utils.GetTime();
	}

	//------------------------------------------------------------------------------------------------
	void EndBound()
	{
		if (m_bBound)
			m_fBound_ms = SLB_Utils.GetTime();

		m_bBound = false;
	}

	//------------------------------------------------------------------------------------------------
	// Falling back

	protected bool m_bWithdraw;
	protected vector m_vWithdraw;

	bool HasWithdraw() { return m_bWithdraw; }
	vector GetWithdraw() { return m_vWithdraw; }

	//------------------------------------------------------------------------------------------------
	void OrderWithdraw(vector place)
	{
		m_bWithdraw = true;
		m_vWithdraw = place;
	}

	//------------------------------------------------------------------------------------------------
	void EndWithdraw() { m_bWithdraw = false; }

	//------------------------------------------------------------------------------------------------
	// While nothing happens the base game walks him

	protected float m_fNextAsleep_ms;

	//! In a vehicle he can do nothing of his own: the base game drives him and gets him out
	bool IsAsleep() { return (m_Squad && m_Squad.IsAsleep()) || IsMounted(); }

	//------------------------------------------------------------------------------------------------
	bool IsMounted()
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(m_Self);
		return character && character.IsInVehicle();
	}

	//------------------------------------------------------------------------------------------------
	void UpdateAsleep()
	{
		float time = SLB_Utils.GetTime();
		if (time < m_fNextAsleep_ms || !m_Self || !SLB_Utils.IsAlive(m_Self))
			return;

		m_fNextAsleep_ms = time + 200;
		m_Squad.Join(this);
		m_Knowledge.Update();
		if (!IsMounted())
			m_Squad.UpdateAsleep(this);
	}

	//------------------------------------------------------------------------------------------------
	void OnWake()
	{
		if (!m_Self)
			return;

		m_Utility.GetAIAgent().SetPermanentLOD(0);
		m_Body.Stop();
		m_Body.m_bAim = false;
		m_Body.m_eStance = m_Controller.GetStance();
	}

	//------------------------------------------------------------------------------------------------
	void OnSleep()
	{
		if (m_Current)
			m_Current.OnStop();

		m_Current = null;
		m_Cover = null;
		m_Main = null;
		m_bBound = false;
		CancelThrow();
		m_Knowledge.m_aContacts.Clear();
		m_Body.Stop();
		m_Body.m_fLean = 0;
		m_Body.m_ePose = SLB_EArmPose.NONE;
		m_Body.m_fHeight = -1;
		m_Body.m_bLow = false;
		m_Body.m_bAim = false;
		m_Body.m_bFire = false;
		m_Body.m_eStance = ECharacterStance.STAND;
		m_Body.ConsumeMove();
		m_Utility.GetAIAgent().SetPermanentLOD(-1);
		if (m_Text)
			m_Text = null;

		m_aShapes.Clear();
	}

	//------------------------------------------------------------------------------------------------
	// Tasks of the squad while it clears a house

	//------------------------------------------------------------------------------------------------
	SLB_ETaskType GetTask() { return m_eTask; }
	vector GetPostPosition() { return m_vTask; }
	vector GetTaskWatch() { return m_vTaskWatch; }
	vector GetTaskPosition() { return m_vTask; }
	float GetSpeed() { return m_Controller.GetVelocity().Length(); }
	void SetTaskWatch(vector watch) { m_vTaskWatch = watch; }
	bool IsHolding() { return m_eTask == SLB_ETaskType.HOLD; }
	bool IsDoorLean() { return m_iDoorLean != 0; }
	int GetDoorLean() { return m_iDoorLean; }
	protected float m_fNextLame_ms;
	protected bool m_bLame;
	protected static const float LAME = 0.35;

	//------------------------------------------------------------------------------------------------
	//! Hit in the legs he only hobbles: he fights from where he is and does not cross open ground
	bool IsLame()
	{
		float time = SLB_Utils.GetTime();
		if (time < m_fNextLame_ms)
			return m_bLame;

		m_fNextLame_ms = time + 700;
		m_bLame = false;
		ChimeraCharacter character = ChimeraCharacter.Cast(m_Self);
		if (character && character.GetDamageManager())
			m_bLame = character.GetDamageManager().GetMovementDamage() > LAME;

		return m_bLame;
	}

	bool IsBlindTask() { return SLB_Utils.GetTime() < m_fBlindEnd_ms; }
	SLB_EArmPose GetBlindPose() { return m_eBlindPose; }
	vector GetBlindTarget() { return m_vBlindTarget; }
	bool IsStationary() { return m_Squad && m_Squad.IsStationary(); }
	string GetName() { return "#" + m_iNumber; }
	bool HasAmmoToSpare() { return m_Gun.HasAmmoToSpare(); }
	protected AIPathfindingComponent m_Pathfinding;

	//------------------------------------------------------------------------------------------------
	AIPathfindingComponent GetPathfinding()
	{
		if (!m_Pathfinding)
			m_Pathfinding = AIPathfindingComponent.Cast(m_Utility.GetAIAgent().FindComponent(AIPathfindingComponent));

		return m_Pathfinding;
	}

	//------------------------------------------------------------------------------------------------
	void StartTask(SLB_ETaskType task, vector position, vector watch, bool first = false)
	{
		m_eTask = task;
		m_vTask = position;
		m_vTaskWatch = watch;
		m_iDoorLean = 0;
		m_fBlindEnd_ms = 0;
		m_sRole = "";
	}

	//------------------------------------------------------------------------------------------------
	void MarkCorner(vector corner)
	{
		m_vCornerDone = corner;
		m_fCornerDone_ms = SLB_Utils.GetTime();
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasLookedAt(vector corner)
	{
		return SLB_Utils.GetTime() - m_fCornerDone_ms < CORNER_DONE_MS && vector.Distance(corner, m_vCornerDone) < 1.6;
	}

	//------------------------------------------------------------------------------------------------
	//! He or a mate who is with him has just looked there
	bool IsCornerDone(vector corner)
	{
		if (HasLookedAt(corner))
			return true;

		if (!m_Squad)
			return false;

		foreach (SLB_Brain mate : m_Squad.GetSoldiers())
		{
			if (mate && mate != this && mate.IsFit() && mate.HasLookedAt(corner) && vector.Distance(mate.GetPosition(), corner) < 5)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Keeps heads down over there while the others move, seen or not
	void Suppress(vector target, float duration_ms)
	{
		m_vSuppress = target;
		m_fSuppressEnd_ms = SLB_Utils.GetTime() + duration_ms;
	}

	//------------------------------------------------------------------------------------------------
	bool IsSuppressing()
	{
		return SLB_Utils.GetTime() < m_fSuppressEnd_ms;
	}

	//------------------------------------------------------------------------------------------------
	vector GetSuppressTarget()
	{
		return m_vSuppress;
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody is near and he neither moves nor fires: say why, and step to where he can do something
	protected void CheckUseful(float time)
	{
		if (time < m_fAsideEnd_ms)
		{
			m_Body.MoveTo(m_vAside, EMovementType.WALK);
			return;
		}

		if (IsSuppressing() && m_eTask == SLB_ETaskType.NONE && !IsThrowing() && !(m_Main && m_Main.m_bVisible))
			m_Gun.Shoot(m_vSuppress);

		int ammo = m_Gun.GetAmmo();
		bool waits = m_eTask == SLB_ETaskType.STACK || IsThrowing() || IsReloading() || (m_eTask == SLB_ETaskType.NONE && IsAtCover());
		bool near = m_Main && m_Main.GetSeenAge() < 3 && vector.Distance(m_Main.m_vPosition, GetPosition()) < USELESS_DISTANCE;
		if (!near || waits || ammo != m_iUsefulAmmo || m_Controller.GetVelocity().Length() > 0.4)
		{
			m_iUsefulAmmo = ammo;
			m_fUseful_ms = time;
			return;
		}

		if (time - m_fUseful_ms < USELESS_MS)
			return;

		m_fUseful_ms = time;
		Log(string.Format("does nothing useful: %1, visible %2, wait '%3'", GetReport(), m_Main.m_bVisible, m_Gun.m_sWait));
		vector right = SLB_Utils.RightOf(SLB_Utils.DirectionXZ(GetPosition(), m_Main.m_vPosition));
		vector target = m_Main.m_vPosition + "0 1.2 0";
		m_iAsideTurn = -m_iAsideTurn;
		for (int i = 0; i < 6; i++)
		{
			float shift = m_iAsideTurn * (0.8 + 0.5 * (i / 2));
			if (i == 1 || i == 3 || i == 5)
				shift = -shift;

			vector place;
			if (!FindOnNavmesh(GetPosition() + right * shift, 0.3, place) || Math.AbsFloat(place[1] - GetPosition()[1]) > 0.8)
				continue;

			if (!SLB_Utils.IsLineClear(place + "0 1.4 0", target, m_Self))
				continue;

			m_vAside = place;
			m_fAsideEnd_ms = time + ASIDE_MS;
			return;
		}

		// Something is better than nothing: fire at where he must be, and choose again
		Suppress(FindOpenView(target), 1500);
		m_Gun.Force(1500);
		if (m_Current)
		{
			m_Current.OnStop();
			m_Current = null;
		}
	}

	//------------------------------------------------------------------------------------------------
	void EndTask()
	{
		m_eTask = SLB_ETaskType.NONE;
		m_bStairs = false;
		m_bPush = false;
		m_sRole = "";
		m_fSuppressEnd_ms = 0;
		m_iDoorLean = 0;
		m_fBlindEnd_ms = 0;
	}

	//------------------------------------------------------------------------------------------------
	void Hold(vector position, vector watch)
	{
		StartTask(SLB_ETaskType.HOLD, position, watch);
	}

	//------------------------------------------------------------------------------------------------
	void LookIntoRoom(vector spot, int lean, vector target)
	{
		StartTask(SLB_ETaskType.STACK, spot, target);
		m_iDoorLean = lean;
	}

	//------------------------------------------------------------------------------------------------
	bool IsLeaningOut()
	{
		return Math.AbsFloat(m_Controller.GetCurrentLeanAmount()) > 0.6;
	}

	//------------------------------------------------------------------------------------------------
	void BlindFire(SLB_EArmPose pose, vector target, float duration_ms)
	{
		m_eBlindPose = pose;
		m_vBlindTarget = target;
		m_fBlindEnd_ms = SLB_Utils.GetTime() + duration_ms;
	}

	//------------------------------------------------------------------------------------------------
	bool CanJoinStack()
	{
		if (!IsFit() || IsThrowing() || (m_eTask != SLB_ETaskType.NONE && m_eTask != SLB_ETaskType.HOLD))
			return false;

		return !(m_Main && m_Main.m_bVisible && vector.Distance(m_Main.m_vPosition, GetPosition()) < 15) && m_Knowledge.m_fSuppression < 0.9;
	}

	//------------------------------------------------------------------------------------------------
	void Call(ECommunicationType type)
	{
		if (m_Utility.m_CommsHandler && !m_Utility.m_CommsHandler.CanBypass())
			m_Utility.m_CommsHandler.AddRequest(new SCR_AITalkRequest(type, null, vector.Zero, 0, false, false, SCR_EAITalkRequestPreset.IRRELEVANT_IMMEDIATE));
	}

	//------------------------------------------------------------------------------------------------
	void StartAt(vector place, vector direction)
	{
		vector transform[4];
		Math3D.AnglesToMatrix(Vector(direction.ToYaw(), 0, 0), transform);
		transform[3] = place;
		ChimeraCharacter.Cast(m_Self).Teleport(transform);
		m_vFacing = direction;

		// Where he was going before means nothing any more
		if (m_Current)
			m_Current.OnStop();

		m_Current = null;
		m_Body.Stop();
	}

	//------------------------------------------------------------------------------------------------
	protected float m_fNextDoor_ms;

	//------------------------------------------------------------------------------------------------
	//! People open doors, the path does not
	void OpenDoorAhead()
	{
		float time = SLB_Utils.GetTime();
		if (time < m_fNextDoor_ms)
			return;

		m_fNextDoor_ms = time + 200;
		vector me = GetPosition();
		m_Body.OpenDoor(me + "0 1 0" + SLB_Utils.DirectionXZ(me, m_Body.m_vMove) * 0.6);
	}

	//------------------------------------------------------------------------------------------------
	// Grenades. The base game does the throw, the arc is ours.

	//------------------------------------------------------------------------------------------------
	bool HasGrenade() { return m_Utility.m_AIInfo.HasRole(EUnitRole.HAS_FRAG_GRENADE); }
	bool HasThrown() { return m_bThrown; }
	void OnGrenadeReleased()
	{
		m_bThrown = true;
		m_fReleased_ms = SLB_Utils.GetTime();
	}

	//------------------------------------------------------------------------------------------------
	//! It is out of his hand, no reason to stand there any longer
	bool IsThrowDone() { return m_bThrown && SLB_Utils.GetTime() - m_fReleased_ms > 900; }
	protected float m_fReleased_ms;
	bool HasGrenadeExploded() { return m_GrenadeWatch && m_GrenadeWatch.HasExploded(); }
	bool IsGrenadeTracked() { return m_GrenadeWatch && m_GrenadeWatch.IsReleased(); }
	SCR_AIThrowGrenadeToBehavior GetThrow() { return m_Throw; }

	//------------------------------------------------------------------------------------------------
	bool IsThrowing()
	{
		return m_Throw && m_Throw.GetActionState() != EAIActionState.COMPLETED && m_Throw.GetActionState() != EAIActionState.FAILED && SLB_Utils.GetTime() - m_fThrowStart_ms < 9000;
	}

	//------------------------------------------------------------------------------------------------
	void CancelThrow()
	{
		if (!m_Throw)
			return;

		if (m_Throw.GetActionState() != EAIActionState.COMPLETED && m_Throw.GetActionState() != EAIActionState.FAILED)
			m_Throw.Fail();

		m_Throw = null;
		m_Controller.SLB_SetArmPose(SLB_EArmPose.NONE);
	}

	//------------------------------------------------------------------------------------------------
	void ThrowGrenade(vector target, SLB_EArmPose pose)
	{
		CancelThrow();
		m_bThrown = false;

		// The last look before the hand goes to the grenade, whoever asked for it
		if (m_vThrowHole == vector.Zero && IsInDoorway(GetPosition()))
		{
			Log("no throw out of the middle of a doorway: " + GetReport());
			return;
		}

		// Somebody stands in the way of it: it would come back from him. A rifle is the answer to that.
		vector along = target - GetPosition();
		along[1] = 0;
		foreach (SLB_Contact contact : m_Knowledge.m_aContacts)
		{
			vector offset = contact.m_vPosition - GetPosition();
			offset[1] = 0;
			float part = vector.Dot(offset, along) / Math.Max(along.LengthSq(), 0.01);
			if (contact.WasSeenWithin(1) && part > 0 && part < 0.7 && vector.DistanceXZ(GetPosition() + along * part, contact.m_vPosition) < 0.7)
			{
				Log("no throw, somebody stands in the way: " + GetReport());
				return;
			}
		}

		if (m_Gun.IsOutsiderNear(target))
		{
			Log("no throw, a player or another group is there: " + GetReport());
			return;
		}

		m_eThrowPose = pose;
		m_fThrowStart_ms = SLB_Utils.GetTime();
		m_GrenadeWatch = new SLB_GrenadeWatch(m_Squad, this, target, pose);
		m_Squad.AddGrenade(m_GrenadeWatch);
		m_Throw = new SCR_AIThrowGrenadeToBehavior(m_Utility, null, target, EWeaponType.WT_FRAGGRENADE, 0);
	}

	//------------------------------------------------------------------------------------------------
	//! While the base game throws his own tree does not run
	void UpdateThrow()
	{
		m_Controller.SLB_SetArmPose(m_eThrowPose);
		if (m_Squad)
			m_Squad.Update(SLB_Utils.GetTime());
	}

	//------------------------------------------------------------------------------------------------
	//! Back to the rifle, the base game leaves an empty hand
	protected void TakeRifle(float time)
	{
		if (time < m_fNextRifle_ms || IsThrowing() || IsReloading() || !m_Controller.GetWeaponManagerComponent())
			return;

		m_fNextRifle_ms = time + 1500;
		BaseWeaponComponent current = m_Controller.GetWeaponManagerComponent().GetCurrentWeapon();
		if (current && (current.GetWeaponType() == EWeaponType.WT_RIFLE || current.GetWeaponType() == EWeaponType.WT_MACHINEGUN || current.GetWeaponType() == EWeaponType.WT_SNIPERRIFLE))
			return;

		array<IEntity> weapons = {};
		m_Controller.GetWeaponManagerComponent().GetWeaponsList(weapons);
		foreach (IEntity entity : weapons)
		{
			BaseWeaponComponent weapon = BaseWeaponComponent.Cast(entity.FindComponent(BaseWeaponComponent));
			if (!weapon || (weapon.GetWeaponType() != EWeaponType.WT_RIFLE && weapon.GetWeaponType() != EWeaponType.WT_MACHINEGUN && weapon.GetWeaponType() != EWeaponType.WT_SNIPERRIFLE))
				continue;

			SCR_AIWeaponHandling.StartWeaponSwitchCharacter(m_Controller, weapon);
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	IEntity GetHeldGrenade()
	{
		BaseWeaponManagerComponent weapons = m_Controller.GetWeaponManagerComponent();
		if (!weapons || !weapons.GetCurrentWeapon())
			return null;

		IEntity weapon = weapons.GetCurrentWeapon().GetOwner();
		if (!weapon || !weapon.FindComponent(GrenadeMoveComponent))
			return null;

		return weapon;
	}

	//------------------------------------------------------------------------------------------------
	bool IsHandThrowing()
	{
		if (!m_Controller.GetAnimationComponent())
			return false;

		SCR_CharacterCommandHandlerComponent handler = SCR_CharacterCommandHandlerComponent.Cast(m_Controller.GetAnimationComponent().GetCommandHandler());
		return handler && handler.IsThrowingAction();
	}

	//------------------------------------------------------------------------------------------------
	vector GetThrowOrigin(vector position, vector target, SLB_EArmPose pose)
	{
		return GetThrowShoulder(position, target, pose) + SLB_Utils.DirectionXZ(position, target) * 0.5;
	}

	//------------------------------------------------------------------------------------------------
	protected vector GetThrowShoulder(vector position, vector target, SLB_EArmPose pose)
	{
		ECharacterStance stance = m_Controller.GetStance();
		if (m_bThrowUpright)
			stance = ECharacterStance.STAND;

		vector origin = position + Vector(0, SLB_Utils.GetEyeHeight(stance) + 0.2 - m_fThrowDrop, 0);
		vector right = SLB_Utils.RightOf(SLB_Utils.DirectionXZ(position, target));
		if (pose == SLB_EArmPose.RIGHT)
			return origin + right * 0.55;

		if (pose == SLB_EArmPose.LEFT)
			return origin - right * 0.55;

		return origin;
	}

	float m_fThrowDrop;		//!< Hand lower than usual, below the top of a window [m]
	bool m_bThrowPlan;		//!< On his way to a throw, or at it
	bool m_bAtThrow;		//!< Stands at the place for his throw, low he would throw into the sill
	bool m_bThrowUpright;	//!< He looks for a place, and gets up to throw

	//------------------------------------------------------------------------------------------------
	//! Nobody throws from a doorway, that is where they shoot at
	bool IsInDoorway(vector position)
	{
		float time = SLB_Utils.GetTime();
		SLB_SeenPoint known;
		foreach (SLB_SeenPoint asked : m_aDoorways)
		{
			if (time < asked.m_fEnd_ms && vector.Distance(position, asked.m_vFor) < 0.06)
				return asked.m_bFound;

			if (!known || asked.m_fEnd_ms < known.m_fEnd_ms)
				known = asked;
		}

		if (m_aDoorways.Count() < DOORWAYS_MAX)
		{
			known = new SLB_SeenPoint();
			m_aDoorways.Insert(known);
		}

		known.m_vFor = position;
		known.m_fEnd_ms = time + DOORWAYS_MS;
		known.m_bFound = LookForDoorway(position);
		return known.m_bFound;
	}

	protected ref array<ref SLB_SeenPoint> m_aDoorways = {};	//!< The last places he has asked about, one look takes up to 300 traces
	protected static const int DOORWAYS_MAX = 6;
	protected static const float DOORWAYS_MS = 1000;

	//------------------------------------------------------------------------------------------------
	protected bool LookForDoorway(vector position)
	{
		vector center, axis;
		if (!SLB_Utils.FindDoorway(position, m_Self, center, axis))
			return false;

		vector offset = position - center;
		offset[1] = 0;
		return Math.AbsFloat(vector.Dot(offset, axis)) < 0.8 && Math.AbsFloat(vector.Dot(offset, SLB_Utils.RightOf(axis))) < SLB_Utils.s_fDoorHalf;
	}

	//------------------------------------------------------------------------------------------------
	bool CanThrow(vector target, SLB_EArmPose pose)
	{
		return CanThrowFrom(GetPosition(), target, pose);
	}

	//------------------------------------------------------------------------------------------------
	float m_fFireChecked_ms;	//!< Last look along the barrel for friends

	//! \param friendsLeave the others go out of the way before he throws
	vector m_vThrowHole;	//!< Between these bars it goes, zero: no window in the way

	//------------------------------------------------------------------------------------------------
	//! Through one hole of a window: the hand comes up right in line with it
	//! \param[out] origin where the grenade leaves the hand
	bool CanThrowThrough(vector position, vector target, vector hole, out vector origin)
	{
		vector direction = SLB_Utils.DirectionXZ(hole, target);
		vector offset = hole - position;
		offset[1] = 0;
		float behind = vector.Dot(offset, direction);
		if (behind < 0.35)
			return false;

		vector line = hole - direction * Math.Max(behind - 0.5, 0.2);
		if (vector.DistanceXZ(line, position) > 0.85)
			return false;

		if (m_Squad)
		{
			vector along = target - line;
			along[1] = 0;
			foreach (SLB_Brain friend : m_Squad.GetSoldiers())
			{
				if (!friend || friend == this || !friend.IsFit() || Math.AbsFloat(friend.GetPosition()[1] - position[1]) > 2)
					continue;

				vector body = friend.GetPosition() - line;
				body[1] = 0;
				float part = Math.Clamp(vector.Dot(body, along) / Math.Max(along.LengthSq(), 0.01), 0, 1);
				if ((body - along * part).Length() < 0.6)
					return false;
			}
		}

		vector eye = position + "0 1.5 0";
		for (float drop = 0; drop < 0.7; drop += 0.2)
		{
			origin = Vector(line[0], position[1] + SLB_Utils.GetEyeHeight(ECharacterStance.STAND) + 0.2 - drop, line[2]);
			if (SLB_Utils.IsLineClear(eye, origin, m_Self) && SLB_Utils.IsThrowClear(origin, target, m_Self))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Nothing over the edge at him himself: then out of the hole of the window which is nearest to that direction
	SLB_EArmPose FindBlindHole(vector target, out vector aim)
	{
		if (!m_Squad)
			return SLB_EArmPose.NONE;

		vector me = GetPosition();
		SLB_Holes holes = SLB_Holes.Get(m_Squad.FindBuildingAt(me));
		if (!holes)
			return SLB_EArmPose.NONE;

		vector eye = me + Vector(0, SLB_Utils.GetEyeHeight(m_Controller.GetStance()), 0);
		vector direction = SLB_Utils.DirectionXZ(me, target);
		int tries;
		foreach (SLB_Hole hole : holes.m_aHoles)
		{
			float distance = vector.DistanceXZ(me, hole.m_vPosition);
			float height = hole.m_vPosition[1] - me[1];
			if (distance < 0.6 || distance > 3.5 || height < 0.7 || height > 2 || vector.Dot(direction, SLB_Utils.DirectionXZ(me, hole.m_vPosition)) < 0.8)
				continue;

			tries++;
			if (tries > 6)
				break;

			vector over = me + "0 1.35 0";
			aim = over + (hole.m_vPosition - over) * 7;
			SLB_EArmPose pose = FindBlindPose(aim);
			if (pose != SLB_EArmPose.NONE)
				return pose;
		}

		return SLB_EArmPose.NONE;
	}

	//------------------------------------------------------------------------------------------------
	bool CanThrowFrom(vector position, vector target, SLB_EArmPose pose, bool friendsLeave = false)
	{
		vector origin = GetThrowOrigin(position, target, pose);
		vector along = target - origin;
		along[1] = 0;
		float length = along.Length();
		if (m_Squad && !friendsLeave)
		{
			foreach (SLB_Brain friend : m_Squad.GetSoldiers())
			{
				if (!friend || friend == this)
					continue;

				vector body = friend.GetPosition();
				vector offset = body - origin;
				offset[1] = 0;
				float part = Math.Clamp(vector.Dot(offset, along) / Math.Max(length * length, 0.01), 0, 1);
				if (vector.DistanceXZ(body, origin + along * part) < 0.6 && Math.AbsFloat(body[1] - position[1]) < 2)
					return false;
			}
		}

		if (!SLB_Utils.IsLineClear(GetThrowShoulder(position, target, pose), origin, m_Self) || !SLB_Utils.IsThrowClear(origin, target, m_Self))
			return false;

		// The arm goes around the frame and not through it
		if (pose != SLB_EArmPose.NONE)
		{
			vector shoulder = GetThrowShoulder(position, target, pose);
			return SLB_Utils.IsLineClear(Vector(position[0], shoulder[1], position[2]), shoulder, m_Self);
		}

		// It leaves the right hand beside him, so the way from there has to be free as well
		vector forward = SLB_Utils.DirectionXZ(position, target);
		vector hand = position + SLB_Utils.RightOf(forward) * 0.36 + forward * 0.55 + "0 1.42 0";
		return SLB_Utils.IsLineClear(origin, hand, m_Self) && SLB_Utils.IsThrowClear(hand, target, m_Self);
	}

	//------------------------------------------------------------------------------------------------
	bool RunFromGrenade(notnull IEntity grenade)
	{
		if (m_Knowledge.m_Grenade == grenade)
			return false;

		if (m_Knowledge.m_Grenade && grenade && vector.Distance(m_Knowledge.m_Grenade.GetOrigin(), GetPosition()) < vector.Distance(grenade.GetOrigin(), GetPosition()))
			return false;

		m_Knowledge.m_Grenade = grenade;

		// His own one came back: the throw is over, run
		if (m_bThrown)
			CancelThrow();

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Looks for the best view only now and then
	vector FindOpenViewSlow(vector target)
	{
		float time = SLB_Utils.GetTime();
		if (time < m_fNextWatch_ms)
			return m_vWatch;

		m_fNextWatch_ms = time + 600;
		m_vWatch = FindOpenView(target);
		return m_vWatch;
	}

	protected vector m_vViewFor;
	protected vector m_vView;
	protected float m_fNextView_ms;
	protected static const float VIEW_MS = 250;

	//------------------------------------------------------------------------------------------------
	//! For somebody on his way: 21 looks around him, but not in every frame
	vector FindOpenViewWalking(vector target)
	{
		float time = SLB_Utils.GetTime();
		if (time < m_fNextView_ms && vector.Distance(target, m_vViewFor) < 1)
			return m_vView;

		m_fNextView_ms = time + VIEW_MS;
		m_vViewFor = target;
		m_vView = FindOpenView(target);
		return m_vView;
	}

	bool IsFit() { return m_Self && SLB_Utils.IsAlive(m_Self); }
	bool IsMovingUp() { return m_Current == m_MoveUp; }

	//------------------------------------------------------------------------------------------------
	//! In place, with a loaded weapon, and nobody has him pinned
	bool IsReadyToCover()
	{
		return !m_Body.m_bMove && !IsReloading() && m_Gun.GetAmmo() > 3 && m_Knowledge.m_fSuppression < 0.8;
	}

	SLB_Body GetBody() { return m_Body; }
	SLB_Knowledge GetKnowledge() { return m_Knowledge; }
	SLB_Gun GetGun() { return m_Gun; }
	SLB_Contact GetMain() { return m_Main; }
	SLB_Cover GetCover() { return m_Cover; }
	SLB_FightFromCover GetFightFromCover() { return m_FightFromCover; }
	IEntity GetEntity() { return m_Self; }
	vector GetPosition() { return m_Self.GetOrigin(); }
	vector GetFacing() { return m_vFacing; }
	bool IsReloading() { return m_Controller.IsReloading(); }
	//! Does what the squad told him, and does not fight or reload on his own
	bool IsAtTask() { return SLB_DoTask.Cast(m_Current) != null; }
	bool IsEscapingGrenade() { return SLB_EscapeGrenade.Cast(m_Current) != null; }

	//------------------------------------------------------------------------------------------------
	string GetReport()
	{
		if (!m_Current)
			return "nothing";

		return m_Current.GetName() + ": " + m_Current.m_sReason;
	}

	//------------------------------------------------------------------------------------------------
	void Log(string text)
	{
		if (m_bDebug || (SLB_Debug.s_bOn && m_sName != ""))
			Print("[SLB] " + m_sName + text);
	}

	string m_sName;		//!< Only for the log of a test

	//------------------------------------------------------------------------------------------------
	// Jobs

	bool HoldsPosition() { return IsStationary(); }

	//------------------------------------------------------------------------------------------------
	//! No job from the squad, or only the one to wait while somebody is after him: then he fights for himself
	bool FightsForHimself()
	{
		if (m_eTask == SLB_ETaskType.NONE)
			return true;

		// Once he is out of the doorway, at his place, it is his own fight. Until then he fires on the move.
		if (m_eTask == SLB_ETaskType.ASSAULT)
			return m_Main && m_Main.GetSeenAge() < 10 && vector.DistanceXZ(GetPosition(), m_vTask) < 1 && IsInside();

		return m_eTask == SLB_ETaskType.HOLD && ((m_Main && m_Main.GetAge() < 15) || m_Knowledge.IsShotAt(5));
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsInside()
	{
		float time = SLB_Utils.GetTime();
		if (time > m_fNextInside_ms)
		{
			m_fNextInside_ms = time + 400;
			m_bInside = SLB_Utils.IsIndoors(GetPosition());
		}

		return m_bInside;
	}

	protected float m_fNextInside_ms;
	protected bool m_bInside;

	//------------------------------------------------------------------------------------------------
	//! Called by the tree on every tick
	void Update()
	{
		// The trigger is only pulled by a shot that was checked in this very tick
		m_Body.m_bFire = false;
		if (!m_Self || !SLB_Utils.IsAlive(m_Self))
			return;

		float time = SLB_Utils.GetTime();
		if (time > m_fNextSense_ms)
		{
			m_fNextSense_ms = time + SENSE_MS;
			int sense = SLB_Perf.Start();
			m_Knowledge.Update();
			SLB_Gun.UpdatePeople(time);
			SLB_Perf.Stop("sense", sense);
			m_Main = m_Knowledge.GetMain();
			if (m_Main)
				m_vFacing = SLB_Utils.DirectionXZ(GetPosition(), m_Main.m_vPosition);

			TrackMove(time);
			TakeRifle(time);
			if (m_Body.m_bMove && SLB_Utils.GetTime() - m_fProgress_ms > 300)
				OpenDoorAhead();

			if (m_Squad)
			{
				m_Squad.Join(this);

				// The map of the place is ready before he needs it
				if (m_Main && m_Main.GetAge() < 60 && vector.Distance(m_Main.m_vPosition, GetPosition()) < 23)
				{
					vector unused;
					FindDangerPoint(m_Main.m_vPosition, unused);
				}

				int squad = SLB_Perf.Start();
				m_Squad.Update(time);
				SLB_Perf.Stop("squad", squad);
			}
		}

		if (time > m_fNextThink_ms && (time != s_fThink_ms || s_iThought < THINK_FRAME_MS))
		{
			// Not all of them in the same frame: whoever comes too late thinks in the next one
			if (time != s_fThink_ms)
			{
				s_fThink_ms = time;
				s_iThought = 0;
			}

			m_fNextThink_ms = time + THINK_MS;
			int think = System.GetTickCount();
			Think(time);
			s_iThought += System.GetTickCount(think);
			SLB_Perf.Stop("think", think);
		}

		int act = SLB_Perf.Start();
		UpdateFront(time);
		if (m_Current)
			m_Current.OnUpdate(time);

		SLB_Perf.Stop("act", act);
		if (SLB_Perf.s_bOn && m_Current)
			SLB_Perf.Stop("  does " + m_Current.ClassName(), act);

		int check = SLB_Perf.Start();
		CheckLow(time);

		// Whoever or whatever started it: a magazine is changed low
		if (IsReloading() && !m_Body.m_bMove)
			m_Body.m_bLow = true;

		int one = SLB_Perf.Start();
		CheckDoorway(time);
		SLB_Perf.Stop("  check doorway", one);
		one = SLB_Perf.Start();
		CheckFriend(time);
		SLB_Perf.Stop("  check friend", one);
		GetAdjust().Update(time, HoldsPlace());
		SLB_LookLog.Add(this, m_Current, time);
		one = SLB_Perf.Start();
		CheckHeight(time);
		SLB_Perf.Stop("  check height", one);
		one = SLB_Perf.Start();
		CheckDuck(time);
		SLB_Perf.Stop("  check duck", one);
		LogReload(time);
		LogTurns(time);
		CheckUseful(time);
		SLB_Perf.Stop("checks", check);
		int after = SLB_Perf.Start();
		HandleWeapon();
		SLB_Perf.Stop("weapon", after);

		if (!m_bDebug)
			return;

		int draw = SLB_Perf.Start();
		Draw(time);
		SLB_Perf.Stop("draw", draw);
	}

	//------------------------------------------------------------------------------------------------
	protected void HandleWeapon()
	{
		// Whatever he does: with the weapon up and the enemy out of sight, the place where he went gets a burst now and then
		if (m_Main && !IsGuardingInside() && m_Body.m_bAim && !m_Body.m_bFire && !m_Main.m_bVisible && !m_Gun.IsShooting() && !IsReloading() && !IsThrowing() && !IsHoldingFire() && m_Body.m_fLean == 0
			&& !(m_Body.m_bMove && m_Body.m_eSpeed == EMovementType.SPRINT) && (m_Main.GetSeenAge() < 10 || (m_Knowledge.IsShotAt(4) && m_Main.GetAge() < 6)))
			m_Gun.PreFire(m_Main, 25);

		// Near an enemy the weapon is only down while he sprints or has no hand free for it
		if (!m_Body.m_bAim && m_Main && m_Main.GetAge() < 90 && !IsReloading() && !IsThrowing() && !(m_Body.m_bMove && m_Body.m_eSpeed == EMovementType.SPRINT)
			&& m_eTask != SLB_ETaskType.STACK && m_eTask != SLB_ETaskType.HOLD && m_Gun.GetAmmo() > 0 && vector.Distance(m_Main.m_vPosition, GetPosition()) < WEAPON_UP_DISTANCE)
			m_Gun.Watch(GetWatchPoint(m_Main));
	}

	protected static const float FRONT_MS = 10000;
	protected vector m_vFront;			//!< The way he pushes, not the way his body happens to point
	protected vector m_vFrontAnchor;
	protected SLB_ETaskType m_eFrontTask;
	protected float m_fFront_ms = -100000;
	protected float m_fNextBehindLog_ms;

	//------------------------------------------------------------------------------------------------
	protected void UpdateFront(float time)
	{
		vector me = GetPosition();
		if (m_eTask != SLB_ETaskType.ASSAULT && m_eTask != SLB_ETaskType.CLEAR)
		{
			m_vFrontAnchor = me;
			m_eFrontTask = SLB_ETaskType.NONE;
			return;
		}

		// A new push: where he is sent to is ahead, wherever he looked before
		if (m_eTask != m_eFrontTask)
		{
			m_eFrontTask = m_eTask;
			if (m_Body.m_bMove && !SLB_Utils.IsAt(me, m_Body.m_vMove, 1))
			{
				m_vFront = SLB_Utils.DirectionXZ(me, m_Body.m_vMove);
				m_vFrontAnchor = me;
				m_fFront_ms = time;
			}
		}

		// Out of a grenade's way or back into cover is no push
		if (m_Knowledge.m_Grenade)
		{
			m_vFrontAnchor = me;
			return;
		}

		if (m_vFront != vector.Zero)
			m_fFront_ms = time;

		if (vector.DistanceXZ(me, m_vFrontAnchor) < 1.2)
			return;

		// One step aside or back does not turn it around
		m_vFront = (m_vFront + SLB_Utils.DirectionXZ(m_vFrontAnchor, me)).Normalized();
		m_vFrontAnchor = me;
		m_fFront_ms = time;
	}

	//------------------------------------------------------------------------------------------------
	vector GetAhead() { return GetPosition() + m_vFront * 6 + "0 1.3 0"; }

	//------------------------------------------------------------------------------------------------
	//! No firing at a guess behind him. Somebody he sees there, or who fires at him from there, is no guess.
	bool IsGuessBehind(vector position)
	{
		float time = SLB_Utils.GetTime();
		if (m_vFront == vector.Zero || time - m_fFront_ms > FRONT_MS || IsStationary())
			return false;

		vector me = GetPosition();
		vector direction = SLB_Utils.DirectionXZ(me, position);
		if (vector.Dot(direction, m_vFront) > -0.2)
			return false;

		// The side he was told to cover is a front as well
		if (m_eTask != SLB_ETaskType.NONE && m_vTaskWatch != vector.Zero && vector.Dot(direction, SLB_Utils.DirectionXZ(me, m_vTaskWatch)) > 0.5)
			return false;

		if (m_Main && (m_Main.m_bVisible || m_Main.GetSeenAge() < 1.5) && vector.Dot(direction, SLB_Utils.DirectionXZ(me, m_Main.m_vPosition)) > 0.5)
			return false;

		if (m_Knowledge.IsShotAt(2) && m_Knowledge.m_vShotFrom != vector.Zero && vector.Dot(direction, SLB_Utils.DirectionXZ(me, m_Knowledge.m_vShotFrom)) > 0.5)
			return false;

		if (time > m_fNextBehindLog_ms)
		{
			m_fNextBehindLog_ms = time + 2000;
			Log(string.Format("NOT BEHIND HIM: no fire at the guess %1 from %2, front %3: %4", position, me, m_vFront, GetReport()));
		}

		return true;
	}

	protected static const float DUCK = 0.1;			//!< As low as it gets without lying down
	protected static const float DUCK_EYES = 0.77;
	protected static const float DUCK_HELMET = 0.92;
	protected float m_fNextDuck_ms;
	protected float m_fDuckEnd_ms;
	protected bool m_bDucks;
	protected bool m_bLowBlind;		//!< The edge is so low that he has to duck for it

	//------------------------------------------------------------------------------------------------
	//! Crouched his helmet still shows over many a sill: whoever hides there gets his head down as well
	protected void CheckDuck(float time)
	{
		if (m_Body.m_bMove || m_Body.m_fLean != 0 || m_Body.GetWantedStance() != ECharacterStance.CROUCH || !m_Current)
		{
			m_bDucks = false;
			return;
		}

		if (m_Body.m_ePose != SLB_EArmPose.NONE)
		{
			if (m_bLowBlind)
				m_Body.m_fHeight = DUCK;

			return;
		}

		string doing = m_Current.GetName();
		if (!IsReloading() && !doing.Contains("HIDE") && doing != "RELOAD")
		{
			m_bDucks = false;
			return;
		}

		if (time > m_fNextDuck_ms)
		{
			m_fNextDuck_ms = time + 250;
			if (m_Main && m_Main.GetAge() < 25)
			{
				vector me = GetPosition();
				vector eye = m_Main.m_vPosition + "0 1.5 0";
				if (SLB_Utils.IsLineClear(eye, me + "0 1.32 0", m_Self) && !SLB_Utils.IsLineClear(eye, me + Vector(0, DUCK_HELMET, 0), m_Self))
				{
					if (!m_bDucks)
						Log("ducks, his helmet would show: " + GetReport());

					m_bDucks = true;
					m_fDuckEnd_ms = time + 1200;
				}
			}
		}

		if (time > m_fDuckEnd_ms)
			m_bDucks = false;

		if (m_bDucks)
			m_Body.m_fHeight = DUCK;
	}

	protected ref SLB_Adjust m_Adjust;

	//------------------------------------------------------------------------------------------------
	//! A place from which he watches, without a routine of its own for the edge he is at
	protected bool HoldsPlace()
	{
		if (!m_Current || m_bOnRoof || !m_Squad || m_bSidestep || m_bLeavesDoorway || IsBlindTask())
			return false;

		if (m_Current.IsInherited(SLB_Hold))
			return true;

		SLB_Defend defend = SLB_Defend.Cast(m_Current);
		if (defend)
			return defend.IsInsideWithoutEdge();

		// Whoever only stops for a moment on his way does not settle there
		if (m_Current.IsInherited(SLB_DoTask) && vector.Distance(GetPosition(), m_vTask) < 1.4)
			return m_eTask == SLB_ETaskType.HOLD || (m_eTask == SLB_ETaskType.CLEAR && !m_bStairs && !m_bPush);

		return false;
	}

	//------------------------------------------------------------------------------------------------
	SLB_Adjust GetAdjust()
	{
		if (!m_Adjust)
			m_Adjust = new SLB_Adjust(this);

		return m_Adjust;
	}

	//------------------------------------------------------------------------------------------------
	//! Moved a little to see better, that still counts as there
	bool IsSettled(vector goal)
	{
		return m_Adjust && m_Adjust.IsSettled(goal);
	}

	protected float m_fNextHeight_ms;

	//------------------------------------------------------------------------------------------------
	//! Behind an edge he only comes up as far as he needs to see and fire over it
	protected void CheckHeight(float time)
	{
		if (m_Body.m_bMove || m_Body.m_fLean != 0 || !m_Body.m_bAim || m_Body.m_bLow || m_Body.m_eStance != ECharacterStance.STAND || m_Body.m_ePose != SLB_EArmPose.NONE || IsThrowing() || m_bThrowUpright)
		{
			m_Body.m_fHeight = -1;
			return;
		}

		if (time < m_fNextHeight_ms)
			return;

		m_fNextHeight_ms = time + 300;
		float before = m_Body.m_fHeight;
		m_Body.m_fHeight = -1;
		vector me = GetPosition();
		vector direction = vector.Direction(me + "0 1.4 0", m_Body.m_vAim).Normalized();
		vector low = me + "0 1.07 0";
		if (SLB_Utils.IsLineClear(low, low + direction * 1.8, m_Self))
			return;

		// Eyes at 1.28, 1.33, 1.39 and 1.45 m, the muzzle is a bit lower
		array<float> eyes = {1.28, 1.33, 1.39, 1.45};
		for (int i = 0; i < eyes.Count(); i++)
		{
			vector muzzle = me + Vector(0, eyes[i] - 0.12, 0);
			if (!SLB_Utils.IsLineClear(muzzle, muzzle + direction * 4, m_Self))
				continue;

			m_Body.m_fHeight = 0.6 + 0.1 * i;
			if (before < 0)
				Log(string.Format("comes up only to height %1 behind the edge: %2", m_Body.m_fHeight, GetReport()));

			return;
		}
	}

	protected bool m_bSidestep;
	protected float m_fSidestep_ms;
	protected float m_fFriendSince_ms;
	protected vector m_vSidestep;

	//------------------------------------------------------------------------------------------------
	//! Behind a friend his rifle is worth nothing: another angle
	protected void CheckFriend(float time)
	{
		if (m_bSidestep)
		{
			m_Body.m_fLean = 0;
			m_Body.MoveTo(m_vSidestep, EMovementType.RUN);
			if (vector.DistanceXZ(GetPosition(), m_vSidestep) < 0.35 || time - m_fSidestep_ms > 1800 || m_Knowledge.m_Grenade)
			{
				m_Body.Stop();
				m_bSidestep = false;
			}

			return;
		}

		if (!IsStationary() || m_Body.m_bMove || IsThrowing() || IsReloading() || m_Knowledge.m_Grenade || time - m_Gun.m_fFriend_ms > 300)
		{
			m_fFriendSince_ms = 0;
			return;
		}

		if (m_fFriendSince_ms == 0)
			m_fFriendSince_ms = time;

		if (time - m_fFriendSince_ms < 700 || time - m_fSidestep_ms < 2500)
			return;

		m_fSidestep_ms = time;
		vector me = GetPosition();
		vector aim = m_Body.m_vAim;
		float offset = Math.RandomFloat(0, 30);
		for (float radius = 0.8; radius < 2.8; radius += 0.4)
		{
			for (int i = 0; i < 12; i++)
			{
				vector place;
				if (!FindOnNavmesh(me + SLB_Utils.RotateY(vector.Forward, offset + 30 * i) * radius, 0.3, place) || Math.AbsFloat(place[1] - me[1]) > 0.5 || !SLB_Utils.IsLineClear(me + "0 1 0", place + "0 1 0", m_Self))
					continue;

				vector eye = place + "0 1.4 0";
				if (m_Squad.IsMateWithin(this, place, 1.2) || IsInDoorway(place) || m_Gun.IsFriendNear(eye, vector.Direction(eye, aim).Normalized()) || !SLB_Utils.IsLineClear(eye, vector.Lerp(eye, aim, 0.9), m_Self))
					continue;

				m_vSidestep = place;
				m_bSidestep = true;
				Log("a friend is in front of his rifle, takes another angle: " + GetReport());
				return;
			}
		}
	}

	protected float m_fNextLow_ms;
	protected float m_fLowEnd_ms;
	int m_iLowTimes;

	//------------------------------------------------------------------------------------------------
	//! The one rule for everybody in a garrison, whatever he has in mind: upright in the view of somebody
	//! outside only to lean out, to throw or to get away from a grenade
	protected void CheckLow(float time)
	{
		if (!IsStationary() || !m_Squad || m_Body.m_fLean != 0 || m_bThrowUpright || m_bAtThrow || IsThrowing() || m_Knowledge.m_Grenade)
		{
			m_Body.m_bLow = false;
			return;
		}

		if (time < m_fNextLow_ms)
			return;

		m_fNextLow_ms = time + 150;
		vector me = GetPosition();
		if (SLB_Utils.IsIndoors(me))
		{
			foreach (SLB_Contact contact : m_Squad.GetContacts())
			{
				if (contact.GetAge() > 20 || vector.Distance(contact.m_vPosition, me) < 7 || SLB_Utils.IsIndoors(contact.m_vPosition))
					continue;

				vector eye = contact.m_vPosition + "0 1.5 0";
				if (!SLB_Utils.IsLineClear(eye, me + "0 1.6 0", m_Self) || SLB_Utils.IsLineClear(eye, me + "0 0.95 0", m_Self))
					continue;

				if (!m_Body.m_bLow)
				{
					m_iLowTimes++;
					Log("stays low, upright he is seen from outside: " + GetReport());
				}

				m_Body.m_bLow = true;
				m_fLowEnd_ms = time + 900;
				return;
			}
		}

		if (time > m_fLowEnd_ms)
			m_Body.m_bLow = false;
	}

	protected static const int DOORWAY_MS = 8;	//!< The search for a place beside the door stops after that [ms]
	protected float m_fNextDoorway_ms;
	protected float m_fInDoorway_ms;
	protected bool m_bLeavesDoorway;
	protected vector m_vBesideDoor;

	//------------------------------------------------------------------------------------------------
	//! Nobody of a garrison stays in a doorway, where he is seen from both sides from head to toe
	protected void CheckDoorway(float time)
	{
		if (!IsStationary() || IsThrowing() || m_Knowledge.m_Grenade || (m_Body.m_bMove && !m_bLeavesDoorway) || (m_Main && m_Main.m_bVisible && vector.Distance(m_Main.m_vPosition, GetPosition()) < 5))
		{
			m_bLeavesDoorway = false;
			m_fInDoorway_ms = 0;
			return;
		}

		if (m_bLeavesDoorway)
		{
			m_Body.m_fLean = 0;
			m_Body.MoveTo(m_vBesideDoor, EMovementType.RUN);
			if (vector.DistanceXZ(GetPosition(), m_vBesideDoor) < 0.35 || time - m_fInDoorway_ms > 2500)
			{
				m_Body.Stop();
				m_bLeavesDoorway = false;
				m_fInDoorway_ms = 0;
			}

			return;
		}

		if (time < m_fNextDoorway_ms)
			return;

		m_fNextDoorway_ms = time + 400;
		vector me = GetPosition();

		// He has not moved since, so nothing is new about it
		if (vector.Distance(me, m_vNoDoorway) < 0.15 && time < m_fNoDoorway_ms)
			return;

		if (!IsInDoorway(me))
		{
			m_fInDoorway_ms = 0;
			m_vNoDoorway = me;
			m_fNoDoorway_ms = time + 4000;
			return;
		}

		if (m_fInDoorway_ms == 0)
		{
			m_fInDoorway_ms = time;
			return;
		}

		float best = -float.MAX;
		int start = System.GetTickCount();
		for (float radius = 1; radius < 2.8; radius += 0.4)
		{
			// Further away is never better than what he has
			if (3 - radius <= best || System.GetTickCount(start) > DOORWAY_MS)
				break;

			for (int i = 0; i < 12; i++)
			{
				vector place;
				if (!FindOnNavmesh(me + SLB_Utils.RotateY(vector.Forward, 30 * i) * radius, 0.3, place) || Math.AbsFloat(place[1] - me[1]) > 0.5 || m_Squad.IsMateWithin(this, place, 1.2))
					continue;

				float score = -radius;
				if (m_Main && !SLB_Utils.IsLineClear(m_Main.m_vPosition + "0 1.5 0", place + "0 1 0", m_Self))
					score += 3;

				// The dear questions last, only for a place that would win
				if (score <= best || !SLB_Utils.IsIndoors(place) || IsInDoorway(place))
					continue;

				best = score;
				m_vBesideDoor = place;
			}
		}

		if (best == -float.MAX)
		{
			m_vNoDoorway = me;
			m_fNoDoorway_ms = time + 3000;
			return;
		}

		m_fInDoorway_ms = time;
		m_bLeavesDoorway = true;
		Log("does not stay in the doorway, steps beside it: " + GetReport());
	}

	protected vector m_vNoDoorway;		//!< Checked: no doorway here, or no place beside it
	protected float m_fNoDoorway_ms;
	protected bool m_bWasReloading;
	protected vector m_vTurnBase;
	protected float m_fTurn_ms;
	protected float m_fNextTurnCheck_ms;

	//------------------------------------------------------------------------------------------------
	//! Every one of them, whoever started it
	protected void LogReload(float time)
	{
		bool reloading = IsReloading();
		if (reloading == m_bWasReloading)
			return;

		m_bWasReloading = reloading;
		if (!reloading || (!m_bDebug && !SLB_Debug.s_bOn))
			return;

		string enemy = "nobody known";
		if (m_Main)
			enemy = string.Format("enemy %1 m, visible %2, can hurt %3, heard %4 s ago", vector.Distance(m_Main.m_vPosition, GetPosition()), m_Main.m_bVisible, m_Main.m_bCanHurt, m_Main.GetAge());

		Log(string.Format("RELOAD STARTS: wanted %1, %2 rounds, %3, moves %4, doing %5", time - m_Gun.m_fAsked_ms < 1000, m_Gun.GetAmmo(), enemy, m_Body.m_bMove, GetReport()));
	}

	//------------------------------------------------------------------------------------------------
	//! Around and back again within three seconds
	protected void LogTurns(float time)
	{
		if (time < m_fNextTurnCheck_ms || (!m_bDebug && !SLB_Debug.s_bOn))
			return;

		m_fNextTurnCheck_ms = time + 100;
		vector facing = SLB_Utils.DirectionXZ(vector.Zero, m_Self.VectorToParent(vector.Forward));
		if (m_vTurnBase == vector.Zero)
			m_vTurnBase = facing;

		if (vector.Dot(facing, m_vTurnBase) > -0.2)
			return;

		if (time - m_fTurn_ms < 3000)
			Log(string.Format("TURNS BACK after %1 s: aims %2 at %3 from %4, moves %5 to %6, shot at %7, %8", (time - m_fTurn_ms) * 0.001, m_Body.m_bAim, m_Body.m_vAim, GetPosition(), m_Body.m_bMove, m_Body.m_vMove, m_Knowledge.IsShotAt(1), GetReport()));

		m_fTurn_ms = time;
		m_vTurnBase = facing;
	}

	//------------------------------------------------------------------------------------------------
	//! Out of sight in the next room, or anywhere else in this house where he cannot follow with his eyes
	bool FindRetreat(vector threat, float reach, out vector place)
	{
		vector me = GetPosition();
		SLB_PostSet house;
		if (m_Squad)
			house = m_Squad.FindBuildingAt(me);

		if (!house)
			return false;

		vector eye = threat + "0 1.5 0";
		float mine = vector.Distance(me, threat);
		float best = float.MAX;
		foreach (vector room : house.m_aPlaces)
		{
			float way = vector.Distance(room, me);
			if (way > reach || way < 0.8 || Math.AbsFloat(room[1] - me[1]) > 1)
				continue;

			// Not past him
			float gain = vector.Distance(room, threat) - mine;
			float score = way - 0.7 * gain;
			if (score >= best || gain < -1.5)
				continue;

			if (SLB_Utils.IsLineClear(eye, room + "0 1.4 0", m_Self) || SLB_Utils.IsLineClear(eye, room + "0 0.7 0", m_Self) || IsInDoorway(room))
				continue;

			best = score;
			place = room;
		}

		return best < float.MAX;
	}

	//------------------------------------------------------------------------------------------------
	//! The way in he covers right now
	bool GetGuarded(out vector way)
	{
		SLB_Defend defend = SLB_Defend.Cast(m_Current);
		return defend && defend.GetGuarded(way);
	}

	//------------------------------------------------------------------------------------------------
	//! They are right at him or in the house: whoever holds it turns there at once
	bool IsBreached()
	{
		return IsStationary() && m_Main && m_Main.GetAge() < 1.5 && vector.Distance(m_Main.m_vPosition, GetPosition()) < 10;
	}

	protected vector m_vDoorAlert;
	protected float m_fDoorAlert_ms = -100000;

	//------------------------------------------------------------------------------------------------
	void OnDoorOpened(vector place, notnull IEntity enemy)
	{
		m_vDoorAlert = place;
		m_fDoorAlert_ms = SLB_Utils.GetTime();
		m_Knowledge.FindOrCreate(enemy).OnSteps(place);
		m_fNextThink_ms = 0;
		Log(string.Format("a door opens %1 m away: %2", vector.Distance(place, GetPosition()), GetReport()));
	}

	//------------------------------------------------------------------------------------------------
	//! Where they come through right now: the door which just opened, or the last place on their way he can see
	bool GetEntrance(out vector entrance)
	{
		if (m_Main && m_Main.m_bVisible)
			return false;

		if (SLB_Utils.GetTime() - m_fDoorAlert_ms < 5000)
		{
			entrance = m_vDoorAlert + "0 1.2 0";
			if (SLB_Utils.IsLineClear(GetPosition() + "0 1.4 0", vector.Lerp(GetPosition() + "0 1.4 0", entrance, 0.85), m_Self))
				return true;
		}

		if (!IsBreached())
			return false;

		if (!FindDangerPoint(m_Main.m_vPosition, entrance))
		{
			entrance = GetWatchPoint(m_Main);
			return true;
		}

		if (entrance[1] - GetPosition()[1] < 0.8)
			entrance[1] = GetPosition()[1] + 1.2;

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! He knows himself when to fire at the door
	protected bool IsGuardingInside()
	{
		SLB_Defend defend = SLB_Defend.Cast(m_Current);
		return defend && defend.IsInside();
	}

	//------------------------------------------------------------------------------------------------
	//! Waiting beside a door the squad decides who fires
	protected bool IsHoldingFire()
	{
		return m_eTask == SLB_ETaskType.STACK || (m_Squad && m_Squad.IsStationary() && !m_Knowledge.IsShotAt(4));
	}

	//------------------------------------------------------------------------------------------------
	protected void Think(float time)
	{
		float current;
		if (m_Current)
			current = m_Current.Rate(true);

		SLB_Decision best;
		float bestRate = 0;
		if (current > 0)
			bestRate = current + SWITCH_MARGIN;

		foreach (SLB_Decision decision : m_aDecisions)
		{
			if (decision == m_Current || decision.GetHighest() <= bestRate)
				continue;

			int measure = SLB_Perf.Start();
			float rate = decision.Rate(false);
			if (SLB_Perf.s_bOn)
				SLB_Perf.Stop("  " + decision.ClassName(), measure);

			if (rate <= bestRate)
				continue;

			best = decision;
			bestRate = rate;
		}

		if (!best)
			return;

		if (m_Current)
			m_Current.OnStop();

		m_Current = best;
		best.m_fStart_ms = time;
		m_vProgress = GetPosition();
		m_fProgress_ms = time;
		best.OnStart();
		Log(GetReport());
	}

	//------------------------------------------------------------------------------------------------
	protected void TrackMove(float time)
	{
		if (m_Body.m_bMove && vector.Distance(GetPosition(), m_vProgress) < 0.4)
			return;

		m_vProgress = GetPosition();
		m_fProgress_ms = time;
	}

	//------------------------------------------------------------------------------------------------
	bool IsMoveFailing()
	{
		return m_Body.m_bMove && SLB_Utils.GetTime() - m_fProgress_ms > 2500;
	}

	//------------------------------------------------------------------------------------------------
	bool HasArrived()
	{
		return SLB_Utils.IsAt(GetPosition(), m_Body.m_vMove, COVER_ARRIVAL);
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody can hit him, or just tried
	bool IsInDanger()
	{
		if (!m_Main)
			return false;

		return m_Main.m_bCanHurt || m_Knowledge.IsShotAt(2);
	}

	//------------------------------------------------------------------------------------------------
	bool SeesFromHeight(vector target, float height)
	{
		vector eye = GetPosition() + Vector(0, height, 0);
		return SLB_Utils.IsLineClear(eye, vector.Lerp(eye, target, 0.95), m_Self);
	}

	//------------------------------------------------------------------------------------------------
	bool FindOnNavmesh(vector position, float reach, out vector result)
	{
		AIPathfindingComponent pathfinding = GetPathfinding();
		return pathfinding && pathfinding.GetClosestPositionOnNavmesh(position, Vector(reach, 2.5, reach), result);
	}

	//------------------------------------------------------------------------------------------------
	//! The enemy himself when he can be seen from here, else the open view next to it. Never a wall or a ceiling.
	vector GetWatchPoint(notnull SLB_Contact contact)
	{
		float time = SLB_Utils.GetTime();
		if (contact.m_bVisible)
			return contact.GetAimPoint();

		if (time < m_fNextWatch_ms)
			return m_vWatch;

		m_fNextWatch_ms = time + 500;
		m_vWatch = contact.GetAimPoint();
		if (!SeesFromHeight(m_vWatch, SLB_Utils.GetEyeHeight(m_Controller.GetStance())))
		{
			vector danger;
			if (FindDangerPoint(contact.m_vPosition, danger) && !IsBehindFriends(GetPosition() + "0 1.4 0", danger))
				m_vWatch = danger;
			else
				m_vWatch = FindOpenView(m_vWatch);
		}

		return m_vWatch;
	}

	protected ref array<ref SLB_SeenPoint> m_aDangers = {};
	protected ref array<ref SLB_SeenPoint> m_aOpenings = {};
	protected static const int SEEN_POINTS = 4;		//!< So many places he asks about within a frame

	//------------------------------------------------------------------------------------------------
	//! The answer about that place, when there is one which still holds
	protected static SLB_SeenPoint FindSeen(notnull array<ref SLB_SeenPoint> points, vector target, float time)
	{
		SLB_SeenPoint best;
		float nearest = 1;
		foreach (SLB_SeenPoint known : points)
		{
			float distance = vector.Distance(target, known.m_vFor);
			if (time >= known.m_fEnd_ms || distance >= nearest)
				continue;

			best = known;
			nearest = distance;
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! Room for a new answer, in place of the oldest
	protected static SLB_SeenPoint AddSeen(notnull array<ref SLB_SeenPoint> points, vector target, vector from, float end)
	{
		SLB_SeenPoint point;
		if (points.Count() < SEEN_POINTS)
		{
			point = new SLB_SeenPoint();
			points.Insert(point);
		}
		else
		{
			point = points[0];
			foreach (SLB_SeenPoint other : points)
			{
				if (other.m_fEnd_ms < point.m_fEnd_ms)
					point = other;
			}
		}

		point.m_vFor = target;
		point.m_vFrom = from;
		point.m_fEnd_ms = end;
		point.m_bFound = false;
		return point;
	}

	//------------------------------------------------------------------------------------------------
	//! On the way the enemy would have to walk to him: the last spot he can see. There he will show up.
	bool FindDangerPoint(vector target, out vector point)
	{
		float time = SLB_Utils.GetTime();
		SLB_SeenPoint seen = FindSeen(m_aDangers, target, time);
		if (seen)
		{
			point = seen.m_vPoint;
			return seen.m_bFound;
		}

		vector me = GetPosition();
		seen = AddSeen(m_aDangers, target, me, time + 350);
		SLB_WalkMap walk = SLB_WalkMap.Find(me, target);
		if (!walk)
			return false;

		if (!walk.m_bDone)
		{
			// The map does not grow more often than that either
			walk.Build(GetPathfinding());
			seen.m_fEnd_ms = time + 40;
			return false;
		}

		vector eye = me + Vector(0, SLB_Utils.GetEyeHeight(m_Controller.GetStance()), 0);
		vector danger;
		seen.m_bFound = walk.FindDangerPoint(me, eye, target, m_Self, danger);
		seen.m_vPoint = danger;
		if (seen.m_bFound)
			m_iDangerFound++;
		else
			m_iDangerNone++;

		point = danger;
		return seen.m_bFound;
	}

	protected static const float OPENING_KEEP_MS = 500;
	static int m_iDangerFound;
	static int m_iDangerNone;

	//------------------------------------------------------------------------------------------------
	//! Nobody aims at a wall: with one in between it is the edge, doorway or window where somebody could come from
	vector ToOpening(vector target)
	{
		// Leaning or with the arms out he sees past the edge in a moment
		if (m_Body.m_fLean != 0 || m_Body.m_ePose != SLB_EArmPose.NONE)
			return target;

		float time = SLB_Utils.GetTime();
		vector me = GetPosition();
		SLB_SeenPoint seen = FindSeen(m_aOpenings, target, time);
		// Whoever runs gets a new answer five times a second, not with every step
		if (seen && (vector.Distance(me, seen.m_vFrom) < 0.4 || (time < seen.m_fEnd_ms - OPENING_KEEP_MS + 200 && vector.Distance(me, seen.m_vFrom) < 1.2)))
		{
			if (seen.m_bFound)
				return seen.m_vPoint;

			return target;
		}

		// He has moved on: the same place, looked at again
		if (seen)
			seen.m_fEnd_ms = 0;

		seen = AddSeen(m_aOpenings, target, me, time + OPENING_KEEP_MS);
		ChimeraCharacter character = ChimeraCharacter.Cast(m_Self);
		vector eye = character.EyePosition();
		if (SLB_Utils.IsLineClear(eye, vector.Lerp(eye, target, 0.95), m_Self))
			return target;

		// Most of the way is open: the thing he hides behind
		vector direction = vector.Direction(eye, target);
		float distance = direction.Length();
		if (distance < 0.5)
			return target;

		direction.Normalize();
		float clear = SLB_Utils.GetClearDistance(eye + direction * 0.4, direction, distance);
		if (clear > 2.5 && clear > 0.7 * distance && Math.AbsFloat(target[1] - eye[1]) < 1.5)
			return target;

		seen.m_bFound = true;
		vector opening;
		if (FindDangerPoint(target, opening) && !IsBehindFriends(eye, opening))
		{
			seen.m_vPoint = opening;
			return opening;
		}

		array<vector> places = {};
		FindLikelyPlaces(target, places);
		float best = float.MAX;
		foreach (vector place : places)
		{
			vector towards = vector.Direction(eye, place).Normalized();
			float score = vector.DistanceXZ(place, target) + 0.5 * vector.Distance(place, eye) + 0.04 * GetTurn(towards);
			if (m_Gun.IsFriendNear(eye, towards))
				score += 6;

			if (score >= best)
				continue;

			best = score;
			opening = place;
		}

		if (best == float.MAX)
			opening = FindOpenView(target);

		seen.m_vPoint = opening;
		return opening;
	}

	//------------------------------------------------------------------------------------------------
	//! He would have to turn around for it and look at his own men: nobody gets to him through them
	protected bool IsBehindFriends(vector eye, vector place)
	{
		vector direction = SLB_Utils.DirectionXZ(eye, place);
		return GetTurn(direction) > 70 && m_Gun.IsFriendNear(eye, direction);
	}

	//------------------------------------------------------------------------------------------------
	//! The enemy is ahead, but the opening on the way to him lies behind. Whoever holds a house fires at any door.
	bool IsAtBack(vector enemy, vector opening)
	{
		if (IsStationary())
			return false;

		vector me = GetPosition();
		vector direction = SLB_Utils.DirectionXZ(me, opening);
		if (vector.Dot(direction, SLB_Utils.DirectionXZ(me, enemy)) > 0 || GetTurn(direction) < 80)
			return false;

		// Fired at from there it is no guess
		return !(m_Knowledge.IsShotAt(2) && m_Knowledge.m_vShotFrom != vector.Zero && vector.Dot(direction, SLB_Utils.DirectionXZ(me, m_Knowledge.m_vShotFrom)) > 0.5);
	}

	//------------------------------------------------------------------------------------------------
	//! How far he would have to turn [deg]
	float GetTurn(vector direction)
	{
		vector facing = m_Self.VectorToParent(vector.Forward);
		facing[1] = 0;
		direction[1] = 0;
		return Math.Acos(Math.Clamp(vector.Dot(facing.Normalized(), direction.Normalized()), -1, 1)) * Math.RAD2DEG;
	}

	//------------------------------------------------------------------------------------------------
	vector FindOpenView(vector target)
	{
		vector eye = GetPosition() + Vector(0, SLB_Utils.GetEyeHeight(m_Controller.GetStance()), 0);
		vector bearing = SLB_Utils.DirectionXZ(eye, target);
		vector best = eye + bearing * 5;
		float bestScore = -float.MAX;
		for (int angle = -100; angle <= 100; angle += 10)
		{
			vector direction = SLB_Utils.RotateY(bearing, angle);
			float clear = SLB_Utils.GetClearDistance(eye + direction * 0.4, direction, 25);
			// Not over his shoulder because it is a long way there, and not at a friend
			float score = Math.Min(clear, 10) - 0.12 * Math.AbsFloat(angle) - 0.04 * GetTurn(direction);
			if (m_Gun.IsFriendNear(eye, direction))
				score -= 6;

			if (score <= bestScore)
				continue;

			bestScore = score;
			best = eye + direction * Math.Max(clear, 1.5) - "0 0.2 0";
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! Edges near the bearing of the enemy where somebody could step out: corners, doorways, windows
	void FindLikelyPlaces(vector target, notnull array<vector> places)
	{
		places.Clear();
		vector danger;
		if (FindDangerPoint(target, danger) && !IsBehindFriends(GetPosition() + "0 1.4 0", danger))
			places.Insert(danger);

		vector eye = GetPosition() + Vector(0, SLB_Utils.GetEyeHeight(m_Controller.GetStance()), 0);
		vector bearing = SLB_Utils.DirectionXZ(eye, target);
		float last = -1;
		for (int angle = -56; angle <= 56; angle += 7)
		{
			vector direction = SLB_Utils.RotateY(bearing, angle);
			float clear = SLB_Utils.GetClearDistance(eye + direction * 0.4, direction, 25);
			if (last >= 0 && Math.AbsFloat(clear - last) > 1.5)
			{
				// Just past the nearer edge, on the open side
				float open = angle;
				if (last > clear)
					open = angle - 7;

				vector place = eye + SLB_Utils.RotateY(bearing, open) * (Math.Min(clear, last) + 0.9) - "0 0.25 0";
				if (Math.Min(clear, last) > 1.2)
					places.Insert(place);
			}

			last = clear;
		}
	}

	//------------------------------------------------------------------------------------------------
	string m_sNoBlind;	//!< For the log

	SLB_EArmPose FindBlindPose(vector target)
	{
		m_bLowBlind = false;
		SLB_EArmPose pose = FindBlindPoseAt(target, SLB_Utils.GetEyeHeight(m_Controller.GetStance()));
		if (pose != SLB_EArmPose.NONE || m_Controller.GetStance() == ECharacterStance.PRONE)
			return pose;

		// The edge is lower than his eyes: with his head down it is not
		string first = m_sNoBlind;
		pose = FindBlindPoseAt(target, DUCK_EYES);
		m_bLowBlind = pose != SLB_EArmPose.NONE;
		if (m_bLowBlind)
			Log("ducks for blind fire over the edge");
		else
			m_sNoBlind = first + " / ducked: " + m_sNoBlind;

		return pose;
	}

	//------------------------------------------------------------------------------------------------
	protected SLB_EArmPose FindBlindPoseAt(vector target, float height)
	{
		vector eye = GetPosition() + Vector(0, height, 0);
		vector direction = vector.Direction(eye, target).Normalized();
		m_sNoBlind = "";
		if (m_Controller.GetStance() == ECharacterStance.PRONE || SLB_Utils.IsLineClear(eye, eye + direction * 1.8, m_Self))
		{
			m_sNoBlind = "nothing in front of his eyes";
			return SLB_EArmPose.NONE;
		}

		vector right = SLB_Utils.RightOf(direction).Normalized();
		vector hands = eye - "0 0.14 0";
		float far = vector.Distance(eye, target);
		float distance = Math.Min(6, 0.8 * far);

		// Out of the window the ground or a wall may come soon, in the house it has to get to them
		if (IsStationary() && far > 14)
			distance = 3;

		array<SLB_EArmPose> poses = {SLB_EArmPose.OVERHEAD, SLB_EArmPose.RIGHT, SLB_EArmPose.LEFT};
		foreach (SLB_EArmPose pose : poses)
		{
			vector shift = SLB_ArmPose.GetShift(pose);
			vector origin = hands + right * shift[0] + vector.Up * shift[1];
			if (SLB_Utils.IsLineClear(hands, origin, m_Self) && SLB_Utils.IsLineClear(origin, origin + direction * distance, m_Self))
				return pose;

			// Only the bar of the window is in front of the barrel: beside it is free
			if (IsStationary() && SLB_Utils.IsLineClear(hands, origin, m_Self) && (SLB_Utils.IsLineClear(origin + right * 0.2, origin + right * 0.2 + direction * distance, m_Self) || SLB_Utils.IsLineClear(origin - right * 0.2, origin - right * 0.2 + direction * distance, m_Self)))
				return pose;

			if (m_bDebug)
				m_sNoBlind += string.Format("%1: up %2, out %3; ", typename.EnumToString(SLB_EArmPose, pose), SLB_Utils.FindAnythingBetween(hands, origin, m_Self), SLB_Utils.FindAnythingBetween(origin, origin + direction * distance, m_Self));
		}

		return SLB_EArmPose.NONE;
	}

	//------------------------------------------------------------------------------------------------
	// Cover

	//------------------------------------------------------------------------------------------------
	bool IsAtCover()
	{
		return m_Cover && SLB_Utils.IsAt(GetPosition(), m_Cover.m_vPosition, COVER_ARRIVAL);
	}

	//------------------------------------------------------------------------------------------------
	void TakeCover(SLB_Cover cover)
	{
		m_Cover = cover;
	}

	//------------------------------------------------------------------------------------------------
	void LeaveCover(string reason, bool useless = false)
	{
		if (!m_Cover)
			return;

		Log("leaves cover: " + reason);
		if (useless || reason.StartsWith("cannot"))
		{
			m_vBadCover = m_Cover.m_vPosition;
			m_fBadCoverEnd_ms = SLB_Utils.GetTime() + COVER_BAD_MS;
		}

		m_Cover = null;
	}

	//------------------------------------------------------------------------------------------------
	//! The best place near him against this enemy, the way there counts too. Progress: how much nearer it has to be.
	SLB_Cover FindCover(vector threat, float progress, float limit)
	{
		vector origin = GetPosition();
		float distance = vector.DistanceXZ(origin, threat);
		m_aConsidered.Clear();
		SLB_Cover best;
		float bestScore = -float.MAX;
		if (progress <= 0 && !IsBad(origin))
		{
			best = SLB_Cover.JudgeEdge(origin, threat, m_Self);
			if (best)
				bestScore = best.m_fScore + 0.7 - OtherEnemies(best.m_vPosition, threat);

			if (best && best.HasExit() && best.m_eHide != ECharacterStance.PRONE && bestScore > 3)
				return best;
		}

		if (limit <= 0)
			limit = Math.Min(COVER_REACH, Math.Max(0.6 * distance, 6));

		bool inside = SLB_Utils.IsIndoors(origin);
		array<vector> places = {};
		CollectPlaces(threat, limit, places);
		int traces = SLB_Utils.GetTraceCount();
		foreach (vector place : places)
		{
			if (SLB_Utils.GetTraceCount() - traces > COVER_TRACES_MAX)
				break;

			float gain = distance - vector.DistanceXZ(place, threat);
			if (distance - gain < COVER_THREAT_MIN || gain < progress || IsBad(place))
				continue;

			float cost = COVER_DISTANCE_WEIGHT * vector.Distance(origin, place) - 0.08 * gain;
			if (COVER_SCORE_MAX - cost <= bestScore)
				continue;

			SLB_Cover cover = SLB_Cover.JudgeEdge(place, threat, m_Self);
			if (!cover || IsBad(cover.m_vPosition) || (m_Squad && m_Squad.IsForbidden(origin, cover.m_vPosition)))
				continue;

			// Alone into a house where somebody waits: that is a job for the squad
			if (m_Squad && !IsStationary() && !inside && m_Squad.IsEnemyHouse(cover.m_vPosition) && SLB_Utils.IsIndoors(cover.m_vPosition))
				continue;

			float score = cover.m_fScore - cost;
			if (score > bestScore)
				score -= WayExposure(origin, cover.m_vPosition, threat) + OtherEnemies(cover.m_vPosition, threat);

			m_aConsidered.Insert(cover.m_vPosition);
			if (score <= bestScore)
				continue;

			best = cover;
			bestScore = score;
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! Hidden while he stands straight, and the head comes past the edge when he leans
	//! \param side the better one first, and the one it works with
	bool CanLeanTo(vector place, vector goal, inout int side)
	{
		vector eye = place + "0 1.5 0";
		if (SLB_Utils.IsLineClear(eye, goal, m_Self))
			return false;

		vector right = SLB_Utils.RightOf(SLB_Utils.DirectionXZ(place, goal));
		float offset = SLB_Cover.LEAN_REACH;
		if (side < 0)
			offset = -offset;

		for (int i = 0; i < 2; i++)
		{
			vector head = eye + right * offset - "0 0.08 0";
			if (SLB_Utils.IsLineClear(eye, head, m_Self) && SLB_Utils.IsLineClear(head, goal, m_Self))
			{
				side = 1;
				if (offset < 0)
					side = -1;

				return true;
			}

			offset = -offset;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	bool FindLeanSpot(vector goal, float reach, out vector place, out int side)
	{
		vector origin = GetPosition();
		side = 1;
		if (!IsCornerDone(origin) && CanLeanTo(origin, goal, side))
		{
			place = origin;
			return true;
		}

		vector direction = SLB_Utils.DirectionXZ(origin, goal);
		float offset = Math.RandomFloat(0, 20);
		for (float radius = 0.4; radius <= reach; radius += 0.4)
		{
			for (int i = 0; i < 18; i++)
			{
				vector spot;
				if (!FindOnNavmesh(origin + SLB_Utils.RotateY(direction, offset + 20 * i) * radius, 0.3, spot) || Math.AbsFloat(spot[1] - origin[1]) > 0.5)
					continue;

				if (IsCornerDone(spot) || !SLB_Utils.IsLineClear(origin + "0 1 0", spot + "0 1 0", m_Self) || !CanLeanTo(spot, goal, side))
					continue;

				if (m_Squad && m_Squad.IsForbidden(origin, spot))
					continue;

				place = spot;
				return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! A place near this one from where he only sees the goal when he leans, and nothing of it otherwise
	bool FindLeanSpotAt(vector origin, vector goal, float reach, out vector place, out int side)
	{
		vector direction = SLB_Utils.DirectionXZ(origin, goal);
		for (float radius = 0; radius <= reach; radius += 0.35)
		{
			for (int i = 0; i < 18; i++)
			{
				if (radius == 0 && i > 0)
					break;

				vector spot;
				side = 1;
				if (!FindOnNavmesh(origin + SLB_Utils.RotateY(direction, 20 * i) * radius, 0.3, spot) || Math.AbsFloat(spot[1] - origin[1]) > 0.5)
					continue;

				if (!SLB_Utils.IsLineClear(origin + "0 1 0", spot + "0 1 0", m_Self) || !CanLeanTo(spot, goal, side) || IsInDoorway(spot))
					continue;

				place = spot;
				return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! From where he can shoot at him, but not where he stood the last time
	bool FindView(vector threat, float reach, vector avoid, out vector place)
	{
		vector origin = GetPosition();
		vector chest = threat + "0 1.2 0";
		vector direction = SLB_Utils.DirectionXZ(origin, threat);
		float offset = Math.RandomFloat(0, 20);
		float best = -float.MAX;
		for (float radius = 0.8; radius <= reach; radius += 0.9)
		{
			for (int i = 0; i < 18; i++)
			{
				vector spot;
				if (!FindOnNavmesh(origin + SLB_Utils.RotateY(direction, offset + 20 * i) * radius, 0.4, spot) || Math.AbsFloat(spot[1] - origin[1]) > 0.7)
					continue;

				if (vector.Distance(spot, threat) < 2.5 || !SLB_Utils.IsLineClear(spot + "0 1.4 0", chest, m_Self))
					continue;

				if (!SLB_Utils.IsLineClear(origin + "0 1 0", spot + "0 1 0", m_Self) && !SLB_Utils.IsLineClear(avoid + "0 1 0", spot + "0 1 0", m_Self))
					continue;

				float score = Math.Min(vector.Distance(spot, avoid), 2.5) - 0.6 * radius;
				if (score <= best)
					continue;

				best = score;
				place = spot;
			}
		}

		return best > -float.MAX;
	}

	//------------------------------------------------------------------------------------------------
	//! The nearest place out of his line, good enough for a moment: around the corner, into a doorway, behind a cupboard
	bool FindHidden(vector threat, float reach, out vector place)
	{
		vector origin = GetPosition();
		vector eye = threat + "0 1.5 0";
		vector direction = SLB_Utils.DirectionXZ(origin, threat);
		float offset = Math.RandomFloat(0, 20);
		for (float radius = 0.8; radius <= reach; radius += 0.7)
		{
			vector best;
			float bestDistance = -1;
			for (int i = 0; i < 18; i++)
			{
				vector spot;
				if (!FindOnNavmesh(origin + SLB_Utils.RotateY(direction, offset + 20 * i) * radius, 0.4, spot) || Math.AbsFloat(spot[1] - origin[1]) > 0.7)
					continue;

				if (SLB_Utils.IsLineClear(eye, spot + "0 1.4 0", m_Self) || SLB_Utils.IsLineClear(eye, spot + "0 0.7 0", m_Self))
					continue;

				// Not through a wall
				if (!SLB_Utils.IsLineClear(origin + "0 1 0", spot + "0 1 0", m_Self))
					continue;

				// Of those equally near the one further from him
				float distance = vector.Distance(spot, threat);
				if (distance <= bestDistance)
					continue;

				bestDistance = distance;
				best = spot;
			}

			if (bestDistance > 0)
			{
				place = best;
				return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsBad(vector place)
	{
		return SLB_Utils.GetTime() < m_fBadCoverEnd_ms && vector.Distance(place, m_vBadCover) < 1.5;
	}

	//------------------------------------------------------------------------------------------------
	//! Hidden from one and in front of the barrel of another is no cover
	protected float OtherEnemies(vector place, vector threat)
	{
		float result;
		foreach (SLB_Contact contact : m_Knowledge.m_aContacts)
		{
			if (vector.Distance(contact.m_vPosition, threat) < 2 || contact.GetAge() > 30)
				continue;

			if (SLB_Utils.IsLineClear(contact.m_vPosition + "0 1.5 0", place + "0 0.8 0", m_Self))
				result += COVER_OTHER_ENEMY;
		}

		if (m_Squad)
			result += m_Squad.GetCrowd(this, place);

		return result;
	}

	//------------------------------------------------------------------------------------------------
	protected float WayExposure(vector from, vector to, vector threat)
	{
		int seen;
		vector enemyEye = threat + "0 1.5 0";
		for (int i = 1; i <= 4; i++)
		{
			if (SLB_Utils.IsLineClear(enemyEye, vector.Lerp(from, to, 0.2 * i) + "0 1.1 0", m_Self))
				seen++;
		}

		return COVER_EXPOSURE_WEIGHT * 0.25 * seen * vector.Distance(from, to);
	}

	//------------------------------------------------------------------------------------------------
	//! Behind the things around him as this enemy sees them, and a ring for walls and houses. The near ones first.
	protected void CollectPlaces(vector threat, float limit, notnull array<vector> places)
	{
		vector origin = GetPosition();
		array<vector> raw = {};
		m_aCoverObjects.Clear();
		GetGame().GetWorld().QueryEntitiesBySphere(origin, limit, OnCoverObject, null, EQueryEntitiesFlags.STATIC);
		foreach (IEntity object : m_aCoverObjects)
		{
			vector center = object.GetOrigin();
			vector away = SLB_Utils.DirectionXZ(threat, center);
			TraceParam trace = new TraceParam();
			trace.Start = center + away * COVER_BEHIND + "0 0.55 0";
			trace.End = center + "0 0.55 0";
			trace.TargetLayers = EPhysicsLayerDefs.FireGeometry;
			trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
			trace.Exclude = m_Self;
			float fraction = SLB_Utils.Trace(trace);
			if (fraction < 1 && fraction > 0.01)
				raw.Insert(center + away * (COVER_BEHIND * (1 - fraction) + COVER_BODY));
		}

		SLB_PostSet house;
		if (IsStationary())
			house = m_Squad.FindBuildingAt(origin);

		if (house)
		{
			foreach (vector room : house.m_aPlaces)
			{
				if (vector.Distance(room, origin) < limit)
					raw.Insert(room);
			}
		}

		vector direction = SLB_Utils.DirectionXZ(origin, threat);
		for (float radius = 2; radius <= limit; radius *= 1.5)
		{
			float offset = Math.RandomFloat(0, 30);
			for (int i = 0; i < 12; i++)
			{
				raw.Insert(origin + SLB_Utils.RotateY(direction, offset + 30 * i) * radius);
			}
		}

		array<ref Tuple2<float, vector>> sorted = {};
		foreach (vector point : raw)
		{
			vector onNavmesh;
			if (!FindOnNavmesh(point, 0.4, onNavmesh))
				continue;

			float way = vector.DistanceSq(origin, onNavmesh);
			int at = sorted.Count();
			while (at > 0 && sorted[at - 1].param1 > way)
				at--;

			sorted.InsertAt(new Tuple2<float, vector>(way, onNavmesh), at);
		}

		foreach (Tuple2<float, vector> entry : sorted)
			places.Insert(entry.param2);
	}

	//------------------------------------------------------------------------------------------------
	protected bool OnCoverObject(IEntity entity)
	{
		if (!entity.GetPhysics() || ChimeraCharacter.Cast(entity) || BaseBuilding.Cast(entity))
			return true;

		vector min, max;
		entity.GetWorldBounds(min, max);
		if (max[1] - min[1] > COVER_OBJECT_HEIGHT)
			m_aCoverObjects.Insert(entity);

		return m_aCoverObjects.Count() < COVER_OBJECTS_MAX;
	}

	//------------------------------------------------------------------------------------------------
	//! Decision and reason above his head, red: the enemy he thinks of, green: his cover, blue: his way
	protected void Draw(float time)
	{
		vector head = GetPosition() + "0 2.3 0";
		if (time < m_fNextDraw_ms)
		{
			if (m_Text)
				m_Text.SetPosition(head[0], head[1], head[2]);
			return;
		}

		m_fNextDraw_ms = time + 200;
		m_Text = DebugTextWorldSpace.Create(GetGame().GetWorld(), GetReport(), DebugTextFlags.CENTER | DebugTextFlags.FACE_CAMERA, head[0], head[1], head[2], 16, ARGB(255, 255, 255, 255), ARGB(140, 0, 0, 0));
		m_aShapes.Clear();
		ShapeFlags flags = ShapeFlags.NOZBUFFER | ShapeFlags.TRANSP;
		vector line[2];
		if (m_Main)
		{
			line[0] = GetPosition() + "0 1.2 0";
			line[1] = line[0] + (m_Main.GetAimPoint() - line[0]).Normalized() * Math.Min(4, vector.Distance(line[0], m_Main.GetAimPoint()));
			m_aShapes.Insert(Shape.CreateLines(ARGB(255, 255, 40, 40), flags, line, 2));
			m_aShapes.Insert(Shape.CreateSphere(ARGB(120, 255, 40, 40), flags, m_Main.GetAimPoint(), 0.25));
		}

		if (m_Body.m_bMove && !HasArrived())
		{
			line[0] = GetPosition() + "0 0.3 0";
			line[1] = m_Body.m_vMove + "0 0.3 0";
			m_aShapes.Insert(Shape.CreateLines(ARGB(255, 60, 140, 255), flags, line, 2));
		}

		if (!m_Cover)
			return;

		vector direction = SLB_Utils.DirectionXZ(m_Cover.m_vPosition, m_Cover.m_vThreat);
		vector right = SLB_Utils.RightOf(direction);
		vector middle = m_Cover.m_vPosition + direction * 0.5;
		for (int i = -2; i <= 2; i++)
		{
			line[0] = middle + right * (0.2 * i);
			line[1] = line[0] + Vector(0, SLB_Utils.GetEyeHeight(m_Cover.m_eHide) + 0.15, 0);
			m_aShapes.Insert(Shape.CreateLines(ARGB(255, 40, 255, 40), flags, line, 2));
		}
	}
}
