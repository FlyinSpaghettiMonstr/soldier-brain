enum SLB_EArmPose
{
	NONE,
	OVERHEAD,	//!< Weapon held up over a wall or the edge of a trench, the head stays down
	RIGHT,		//!< Arms out around a corner
	LEFT,
	COWER		//!< Head down and a hand on the helmet, the weapon is held close
}

//! One arm which is bent so that the hand gets to another place while it keeps its direction.
//! The offsets are added to whatever the animations do, so aiming and recoil still work.
class SLB_ArmChain : Managed
{
	protected IEntity m_Entity;
	protected TNodeId m_iShoulder;
	protected TNodeId m_iArm;
	protected TNodeId m_iArmTwist;
	protected TNodeId m_iForeArm;
	protected TNodeId m_iForeArmTwist;
	protected TNodeId m_iHand;

	// What is added to the animated bones at the moment
	protected vector m_vArm[4];
	protected vector m_vForeArm[4];
	protected vector m_vHand[4];

	// Only for an empty hand
	protected bool m_bTarget;
	protected vector m_vTarget;
	protected float m_fWeight;
	protected float m_fRoll;

	protected static const float REACH = 0.985;

	//------------------------------------------------------------------------------------------------
	void SLB_ArmChain(notnull IEntity entity, string side)
	{
		m_Entity = entity;
		Animation animation = entity.GetAnimation();
		m_iShoulder = animation.GetBoneIndex(side + "Shoulder");
		m_iArmTwist = animation.GetBoneIndex(side + "ArmTwist");
		m_iForeArmTwist = animation.GetBoneIndex(side + "ForeArmTwist");
		m_iArm = animation.GetBoneIndex(side + "Arm");
		m_iForeArm = animation.GetBoneIndex(side + "ForeArm");
		m_iHand = animation.GetBoneIndex(side + "Hand");
		Math3D.MatrixIdentity4(m_vArm);
		Math3D.MatrixIdentity4(m_vForeArm);
		Math3D.MatrixIdentity4(m_vHand);
	}

	//------------------------------------------------------------------------------------------------
	void Reset()
	{
		if (!m_Entity)
			return;

		Math3D.MatrixIdentity4(m_vArm);
		Math3D.MatrixIdentity4(m_vForeArm);
		Math3D.MatrixIdentity4(m_vHand);
		Write();
	}

	//------------------------------------------------------------------------------------------------
	protected void Write()
	{
		Animation animation = m_Entity.GetAnimation();
		animation.SetBoneMatrix(m_Entity, m_iArm, m_vArm);
		animation.SetBoneMatrix(m_Entity, m_iForeArm, m_vForeArm);
		animation.SetBoneMatrix(m_Entity, m_iHand, m_vHand);
	}

	//------------------------------------------------------------------------------------------------
	//! Brings the hand to a point in the space of the soldier
	void ApplyTowards(vector target, float weight, float roll)
	{
		m_bTarget = true;
		m_vTarget = target;
		m_fWeight = weight;
		m_fRoll = roll;
		Apply(vector.Zero);
		m_bTarget = false;
	}

	//------------------------------------------------------------------------------------------------
	//! Shift of the hand in the space of the soldier
	void Apply(vector shift)
	{
		// The local matrices never contain our own offsets, so this is the pose of the animation
		Animation animation = m_Entity.GetAnimation();
		vector shoulder[4], baseArm[4], armTwist[4], baseForeArm[4], foreArmTwist[4], baseHand[4];
		if (!animation.GetBoneMatrix(m_iShoulder, shoulder))
			return;

		Append(animation, m_iArm, shoulder, baseArm);
		Append(animation, m_iArmTwist, baseArm, armTwist);
		Append(animation, m_iForeArm, armTwist, baseForeArm);
		Append(animation, m_iForeArmTwist, baseForeArm, foreArmTwist);
		Append(animation, m_iHand, foreArmTwist, baseHand);

		vector origin = baseArm[3];
		vector upper = baseForeArm[3] - origin;
		vector lower = baseHand[3] - baseForeArm[3];
		float upperLength = upper.Length();
		float lowerLength = lower.Length();
		if (upperLength < 0.1 || lowerLength < 0.1 || upperLength > 0.6 || lowerLength > 0.6)
			return;

		if (m_bTarget)
			shift = (m_vTarget - baseHand[3]) * m_fWeight;

		vector reach = baseHand[3] + shift - origin;
		float distance = Math.Clamp(reach.Length(), Math.AbsFloat(upperLength - lowerLength) + 0.05, REACH * (upperLength + lowerLength));
		vector direction = reach.Normalized();

		// The elbow stays on the side where it was
		vector pole = upper - direction * vector.Dot(upper, direction);
		if (pole.LengthSq() < 0.0001)
			pole = "0 -1 0" - direction * vector.Dot("0 -1 0", direction);

		pole.Normalize();
		float cosine = Math.Clamp((upperLength * upperLength + distance * distance - lowerLength * lowerLength) / (2 * upperLength * distance), -1, 1);
		vector newUpper = direction * upperLength * cosine + pole * upperLength * Math.Sqrt(1 - cosine * cosine);
		vector newLower = direction * distance - newUpper;

		vector turnedForeArm[3], turnedHand[3], newArm[3], newForeArm[3];
		for (int i = 0; i < 3; i++)
		{
			newArm[i] = Turn(baseArm[i], upper, newUpper);
			turnedForeArm[i] = Turn(baseForeArm[i], upper, newUpper);
			turnedHand[i] = Turn(baseHand[i], upper, newUpper);
		}

		vector turnedLower = Turn(lower, upper, newUpper);
		for (int i = 0; i < 3; i++)
		{
			newForeArm[i] = Turn(turnedForeArm[i], turnedLower, newLower);
			turnedHand[i] = Turn(turnedHand[i], turnedLower, newLower);
		}

		for (int i = 0; i < 3; i++)
		{
			m_vArm[i] = InSpace(newArm[i], baseArm[0], baseArm[1], baseArm[2]);
			m_vForeArm[i] = InSpace(newForeArm[i], turnedForeArm[0], turnedForeArm[1], turnedForeArm[2]);

			// The empty hand turns with the arm, a hand with a weapon keeps its direction
			vector hand = baseHand[i];
			if (m_bTarget)
				hand = Rotate(turnedHand[i], newLower.Normalized(), m_fRoll * m_fWeight);

			m_vHand[i] = InSpace(hand, turnedHand[0], turnedHand[1], turnedHand[2]);
		}

		Write();
	}

	//------------------------------------------------------------------------------------------------
	protected void Append(Animation animation, TNodeId bone, vector parent[4], out vector result[4])
	{
		vector local[4];
		animation.GetBoneLocalMatrix(bone, local);
		Math3D.MatrixMultiply4(parent, local, result);
	}

	//------------------------------------------------------------------------------------------------
	protected vector InSpace(vector axis, vector x, vector y, vector z)
	{
		return Vector(vector.Dot(axis, x), vector.Dot(axis, y), vector.Dot(axis, z));
	}

	//------------------------------------------------------------------------------------------------
	static vector Rotate(vector v, vector axis, float angle)
	{
		float cosine = Math.Cos(angle * Math.DEG2RAD);
		return v * cosine + axis * v * Math.Sin(angle * Math.DEG2RAD) + axis * (vector.Dot(axis, v) * (1 - cosine));
	}

	//------------------------------------------------------------------------------------------------
	//! Shortest rotation which brings one direction to the other
	protected vector Turn(vector v, vector from, vector to)
	{
		vector a = from.Normalized();
		vector b = to.Normalized();
		vector axis = a * b;
		float cosine = vector.Dot(a, b);
		if (cosine < -0.999)
			return v;

		return v * cosine + axis * v + axis * (vector.Dot(axis, v) / (1 + cosine));
	}
}

//! Holds the weapon or a grenade out of the cover without showing the head
class SLB_ArmPose : Managed
{
	protected IEntity m_Entity;
	protected ref SLB_ArmChain m_Right;
	protected ref SLB_ArmChain m_Left;
	protected SLB_EArmPose m_ePose;
	protected vector m_vShift;
	protected bool m_bRunning;
	protected float m_fCower;	//!< 0..1
	protected TNodeId m_iHead;
	protected TNodeId m_iNeck;

	static const float HEIGHT = 0.42;
	static const float SIDE = 0.42;
	protected static const float SPEED = 1.6;	//!< [m/s]
	protected static const float COWER_SPEED = 3;
	protected static const float BOW = 40;	//!< [deg]
	protected static const float HAND_ROLL = 150;	//!< [deg]
	protected static const vector HAND_ON_HELMET = "-0.04 0.13 0.08";

	//------------------------------------------------------------------------------------------------
	void SLB_ArmPose(notnull IEntity entity)
	{
		m_Entity = entity;
		m_Right = new SLB_ArmChain(entity, "Right");
		m_Left = new SLB_ArmChain(entity, "Left");
		m_iHead = entity.GetAnimation().GetBoneIndex("Head");
		m_iNeck = entity.GetAnimation().GetBoneIndex("Neck3");
	}

	//------------------------------------------------------------------------------------------------
	void ~SLB_ArmPose()
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(UpdateFrame);
	}

	//------------------------------------------------------------------------------------------------
	void SetPose(SLB_EArmPose pose)
	{
		m_ePose = pose;
		if (m_bRunning)
			return;

		m_bRunning = true;
		GetGame().GetCallqueue().CallLater(UpdateFrame, 0, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateFrame()
	{
		// The dead let go
		if (!SLB_Utils.IsAlive(m_Entity))
			m_ePose = SLB_EArmPose.NONE;

		if (Update(GetGame().GetWorld().GetTimeSlice()))
			return;

		m_bRunning = false;
		GetGame().GetCallqueue().Remove(UpdateFrame);
	}

	//------------------------------------------------------------------------------------------------
	static vector GetShift(SLB_EArmPose pose)
	{
		switch (pose)
		{
			case SLB_EArmPose.OVERHEAD:	return Vector(0, HEIGHT, 0.05);
			case SLB_EArmPose.RIGHT:	return Vector(SIDE, 0, 0);
			case SLB_EArmPose.LEFT:		return Vector(-SIDE, 0, 0);
			case SLB_EArmPose.COWER:	return Vector(0, -0.12, -0.05);
		}

		return vector.Zero;
	}

	//------------------------------------------------------------------------------------------------
	//! False when the arms are back in the normal pose
	protected bool Update(float timeSlice)
	{
		if (!m_Entity)
			return false;

		vector wanted = GetShift(m_ePose);
		vector difference = wanted - m_vShift;
		float step = SPEED * timeSlice;
		if (difference.Length() <= step)
			m_vShift = wanted;
		else
			m_vShift = m_vShift + difference.Normalized() * step;

		float cower;
		if (m_ePose == SLB_EArmPose.COWER)
			cower = 1;

		if (cower > m_fCower)
			m_fCower = Math.Min(1, m_fCower + COWER_SPEED * timeSlice);
		else
			m_fCower = Math.Max(0, m_fCower - COWER_SPEED * timeSlice);

		BowHead(m_fCower);
		if (m_ePose == SLB_EArmPose.NONE && m_vShift == vector.Zero && m_fCower == 0)
		{
			m_Right.Reset();
			m_Left.Reset();
			return false;
		}

		m_Right.Apply(m_vShift);
		vector head[4];
		if (m_fCower > 0 && m_Entity.GetAnimation().GetBoneMatrix(m_iHead, head))
			m_Left.ApplyTowards(head[3] + HAND_ON_HELMET, m_fCower, HAND_ROLL);
		else
			m_Left.Apply(m_vShift);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void BowHead(float weight)
	{
		Animation animation = m_Entity.GetAnimation();
		vector neck[4], local[4], head[4], custom[4];
		if (!animation.GetBoneMatrix(m_iNeck, neck))
			return;

		animation.GetBoneLocalMatrix(m_iHead, local);
		Math3D.MatrixMultiply4(neck, local, head);
		Math3D.MatrixIdentity4(custom);
		for (int i = 0; i < 3; i++)
		{
			vector turned = SLB_ArmChain.Rotate(head[i], vector.Right, BOW * weight);
			custom[i] = Vector(vector.Dot(turned, head[0]), vector.Dot(turned, head[1]), vector.Dot(turned, head[2]));
		}

		animation.SetBoneMatrix(m_Entity, m_iHead, custom);
	}
}

modded class SCR_CharacterControllerComponent
{
	protected ref SLB_ArmPose m_SLB_ArmPose;
	protected SLB_EArmPose m_eSLB_ArmPose;
	SLB_Gun m_SLB_Gun;		//!< Only for men with a brain, and only where that runs

	//------------------------------------------------------------------------------------------------
	//! Called on the server, shown everywhere
	void SLB_SetArmPose(SLB_EArmPose pose)
	{
		if (pose == m_eSLB_ArmPose)
			return;

		SLB_RpcDo_ArmPose(pose);
		Rpc(SLB_RpcDo_ArmPose, pose);
	}

	//------------------------------------------------------------------------------------------------
	SLB_EArmPose SLB_GetArmPose()
	{
		return m_eSLB_ArmPose;
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void SLB_RpcDo_ArmPose(SLB_EArmPose pose)
	{
		m_eSLB_ArmPose = pose;
		if (!m_SLB_ArmPose)
		{
			if (pose == SLB_EArmPose.NONE || !GetCharacter())
				return;

			m_SLB_ArmPose = new SLB_ArmPose(GetCharacter());
		}

		m_SLB_ArmPose.SetPose(pose);
	}

	protected static const int SLB_LAUNCH_TRIES = 4;
	protected static const float SLB_LAUNCH_ERROR = 0.025;

	//------------------------------------------------------------------------------------------------
	//! Called on the server when the grenade has just left the hand
	void SLB_Lob(notnull IEntity grenade, vector origin, vector velocity)
	{
		SLB_Launch(grenade, origin, velocity);
		RplComponent replication = RplComponent.Cast(grenade.FindComponent(RplComponent));
		if (replication)
			Rpc(SLB_RpcDo_Lob, replication.Id(), origin, velocity);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void SLB_RpcDo_Lob(RplId id, vector origin, vector velocity)
	{
		RplComponent replication = RplComponent.Cast(Replication.FindItem(id));
		if (replication && replication.GetEntity())
			SLB_Launch(replication.GetEntity(), origin, velocity);
	}

	//------------------------------------------------------------------------------------------------
	//! The launch speed of the prefab cannot be changed, but the speed of the thrower is added to it
	protected void SLB_Launch(notnull IEntity grenade, vector origin, vector velocity)
	{
		ProjectileMoveComponent movement = ProjectileMoveComponent.Cast(grenade.FindComponent(ProjectileMoveComponent));
		if (!movement)
			return;

		float speed;
		IEntityComponentSource source = movement.GetComponentSource(grenade);
		if (!source || !source.Get("InitSpeed", speed))
			return;

		vector direction = velocity.Normalized();
		grenade.SetOrigin(origin);

		// The game varies its own speed by some percent, which is a lot for a gentle throw. Take that off again.
		vector error;
		for (int i = 0; i < SLB_LAUNCH_TRIES; i++)
		{
			movement.Launch(direction, velocity - direction * speed - error, 1, grenade, GetCharacter(), GetCharacter(), null, null);
			vector difference = movement.GetVelocity() - velocity;
			if (difference.Length() < SLB_LAUNCH_ERROR * velocity.Length())
				break;

			error = error + difference;
		}

		// The launch forgets who threw it
		movement.SetInstigator(Instigator.CreateInstigator(GetCharacter()));
		BaseTriggerComponent trigger = BaseTriggerComponent.Cast(grenade.FindComponent(BaseTriggerComponent));
		if (trigger)
			trigger.SetInstigator(Instigator.CreateInstigator(GetCharacter()));
	}
}

modded class SCR_CharacterCommandHandlerComponent
{
	//------------------------------------------------------------------------------------------------
	//! The game lifts the barrel when a wall is in front of it. With the arms held around that wall this would keep him from firing.
	override bool HandleWeaponObstruction(CharacterInputContext pInputCtx, float pDt, int pCurrentCommandID)
	{
		if (m_CharacterControllerComp)
		{
			SLB_EArmPose pose = m_CharacterControllerComp.SLB_GetArmPose();
			// A barrel which is up already has to come down first, the game does that
			if ((pose == SLB_EArmPose.OVERHEAD || pose == SLB_EArmPose.LEFT || pose == SLB_EArmPose.RIGHT) && m_CharacterControllerComp.GetObstructionAlpha() < 0.02)
				return false;
		}

		return HandleWeaponObstructionDefault(pInputCtx, pDt, pCurrentCommandID);
	}

	//------------------------------------------------------------------------------------------------
	//! The brain looks along the barrel 5 to 25 times a second, the weapon fires in every frame in between
	override bool HandleWeaponFire(CharacterInputContext pInputCtx, float pDt, int pCurrentCommandID)
	{
		if (m_CharacterControllerComp && m_CharacterControllerComp.m_SLB_Gun && pInputCtx.WeaponIsPullingTrigger() && !m_CharacterControllerComp.m_SLB_Gun.MayKeepFiring())
			pInputCtx.SetWeaponPullTrigger(false);

		return HandleWeaponFireDefault(pInputCtx, pDt, pCurrentCommandID);
	}
}
