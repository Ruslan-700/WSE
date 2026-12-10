#include "WSEAgentOperationsContext.h"

#include "WSE.h"
#include "warband.h"

void AgentSetAnimationProgress(WSEAgentOperationsContext *context)
{
	int agent_no, channel_no, value;

	context->ExtractAgentNo(agent_no);
	context->ExtractValue(value);
	context->ExtractBoundedValue(channel_no, 0, 2);

	warband->cur_mission->agents[agent_no].action_channels[channel_no].target_progress = (float)(value % warband->basic_game.fixed_point_multiplier) / warband->basic_game.fixed_point_multiplier;
}

int AgentGetDamageModifier(WSEAgentOperationsContext *context)
{
	int agent_no;

	context->ExtractAgentNo(agent_no);

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

	return rglRound(agent->modifiers[0] * 100);
}

int AgentGetRangedDamageModifier(WSEAgentOperationsContext *context)
{
	int agent_no;

	context->ExtractAgentNo(agent_no);

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

	return rglRound(agent->modifiers[1] * 100);
}

int AgentGetAccuracyModifier(WSEAgentOperationsContext *context)
{
	int agent_no;

	context->ExtractAgentNo(agent_no);

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

	return rglRound(agent->modifiers[2] * 100);
}

int AgentGetSpeedModifier(WSEAgentOperationsContext *context)
{
	int agent_no;

	context->ExtractAgentNo(agent_no);

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

	return rglRound(agent->modifiers[3] * 100);
}

int AgentGetReloadSpeedModifier(WSEAgentOperationsContext *context)
{
	int agent_no;

	context->ExtractAgentNo(agent_no);

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

	return rglRound(agent->modifiers[4] * 100);
}

int AgentGetUseSpeedModifier(WSEAgentOperationsContext *context)
{
	int agent_no;

	context->ExtractAgentNo(agent_no);

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

	return rglRound(agent->modifiers[5] * 100);
}

int AgentGetItemModifier(WSEAgentOperationsContext *context)
{
	int agent_no;
	
	context->ExtractAgentNo(agent_no);

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

	return agent->type == wb::at_horse ? agent->horse_item.get_modifier() : -1;
}

int AgentGetItemSlotModifier(WSEAgentOperationsContext *context)
{
	int agent_no, slot_no;
	
	context->ExtractAgentNo(agent_no);
	context->ExtractBoundedValue(slot_no, 0, NUM_ITEM_SLOTS);

	return warband->cur_mission->agents[agent_no].items[slot_no].get_modifier();
}

int AgentGetAnimationProgress(WSEAgentOperationsContext *context)
{
	int agent_no, channel_no;
	
	context->ExtractAgentNo(agent_no);
	context->ExtractBoundedValue(channel_no, 0, 2);

	return rglRound(warband->cur_mission->agents[agent_no].action_channels[channel_no].progress * 100.0f);
}

int AgentGetDna(WSEAgentOperationsContext *context)
{
	int agent_no;
	
	context->ExtractAgentNo(agent_no);

	return warband->cur_mission->agents[agent_no].dna;
}

int AgentGetGroundSceneProp(WSEAgentOperationsContext *context)
{
	int agent_no;

	context->ExtractAgentNo(agent_no);

	rgl::entity *entity = warband->cur_mission->agents[agent_no].get_ground_entity();

	if (!entity || entity->object_type != 12)
		return -1;

	wb::mission_object *object = &warband->cur_mission->mission_objects[entity->object_no];

	if (object->meta_type == wb::mt_scene_prop || object->meta_type == wb::mt_spawned_prop)
		return object->no;
	else
		return -1;
}

int AgentGetItemSlotAmmo(WSEAgentOperationsContext *context)
{
	int agent_no, item_slot_no;

	context->ExtractAgentNo(agent_no);
	context->ExtractBoundedValue(item_slot_no, 0, NUM_ITEM_SLOTS);

	return warband->cur_mission->agents[agent_no].items[item_slot_no].get_ammo();
}

void AgentSetItemSlotAmmo(WSEAgentOperationsContext *context)
{
	int agent_no, item_slot_no, value;

	context->ExtractAgentNo(agent_no);
	context->ExtractBoundedValue(item_slot_no, 0, NUM_ITEM_SLOTS);
	context->ExtractValue(value);

	warband->cur_mission->agents[agent_no].items[item_slot_no].set_ammo(value);
}

int AgentGetItemSlotHitPoints(WSEAgentOperationsContext *context)
{
	int agent_no, item_slot_no;

	context->ExtractAgentNo(agent_no);
	context->ExtractBoundedValue(item_slot_no, 0, NUM_ITEM_SLOTS);

	return warband->cur_mission->agents[agent_no].items[item_slot_no].get_health();
}

void AgentSetItemSlotHitPoints(WSEAgentOperationsContext *context)
{
	int agent_no, item_slot_no, value;

	context->ExtractAgentNo(agent_no);
	context->ExtractBoundedValue(item_slot_no, 0, NUM_ITEM_SLOTS);
	context->ExtractValue(value);

	warband->cur_mission->agents[agent_no].items[item_slot_no].set_health(value);
}

int AgentGetWieldedItemSlotNo(WSEAgentOperationsContext *context)
{
	int agent_no, hand_no;

	context->ExtractAgentNo(agent_no);
	context->ExtractBoundedValue(hand_no, 0, 2);

	return warband->cur_mission->agents[agent_no].wielded_items[hand_no];
}
/*
void AgentGetBonePosition(WSEAgentOperationsContext *context)
{
	int preg, agent_no, bone_no;
	bool use_global_axis;
	
	context->ExtractRegister(preg);
	context->ExtractAgentNo(agent_no);
	context->ExtractValue(bone_no);
	context->ExtractBoolean(use_global_axis);

	rgl::strategic_entity *entity = warband->cur_mission->agents[agent_no].entity;

	if (!entity)
		return;

	rgl::skeleton *skeleton = entity->skeleton;
	
	if (!skeleton || bone_no < 0 || bone_no >= skeleton->num_bones)
		return;

	if (use_global_axis)
	{
		rgl::matrix position = warband->cur_mission->agents[agent_no].scaled_frame;
		position.transform_to_parent(position, skeleton->get_bone_position(bone_no));
		warband->basic_game.position_registers[preg] = position;
	}
	else
	{
		warband->basic_game.position_registers[preg] = skeleton->get_bone_position(bone_no);
	}
}
*/
int AgentGetScale(WSEAgentOperationsContext *context)
{
	int agent_no;

	context->ExtractAgentNo(agent_no);

	return rglRound(warband->cur_mission->agents[agent_no].scale * warband->basic_game.fixed_point_multiplier);
}

void AgentSetForcedLod(WSEAgentOperationsContext *context)
{
	int agent_no, level;

	context->ExtractAgentNo(agent_no);
	context->ExtractBoundedValue(level, 0, 6);

	rgl::strategic_entity *entity = warband->cur_mission->agents[agent_no].entity;

	if (entity)
		entity->flags = (entity->flags & ~0xF0) | (level << 4);
}

int AgentGetItemSlotFlags(WSEAgentOperationsContext *context)
{
	int agent_no, item_slot_no;

	context->ExtractAgentNo(agent_no);
	context->ExtractBoundedValue(item_slot_no, 0, NUM_ITEM_SLOTS);

	return warband->cur_mission->agents[agent_no].items[item_slot_no].item_flags;
}

void AgentAiGetMoveTargetPosition(WSEAgentOperationsContext *context)
{
	int preg, agent_no;
	
	context->ExtractRegister(preg);
	context->ExtractAgentNo(agent_no);

	wb::agent *agent = &warband->cur_mission->agents[agent_no];
	
	warband->basic_game.position_registers[preg].o = agent->ai.target_position;
	warband->basic_game.position_registers[preg].rot.f = agent->ai.target_direction;
	warband->basic_game.position_registers[preg].rot.u = rgl::vector4(0.0f, 0.0f, 1.0f);
	warband->basic_game.position_registers[preg].orthonormalize();
	warband->basic_game.position_registers[preg].rotate_z(DEG2RAD(180));
}

void AgentSetHorse(WSEAgentOperationsContext *context)
{
	int agent_no, horse_agent_no;
	
	context->ExtractAgentNo(agent_no);
	context->ExtractValue(horse_agent_no);

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

	if (warband->cur_mission->agents.is_valid_index(agent->horse_agent_no))
	{
		warband->cur_mission->agents[agent->horse_agent_no].rider_agent_no = -1;
		warband->cur_mission->agents[agent->horse_agent_no].ai.behavior = wb::aisb_hold;
		warband->cur_mission->agents[agent->horse_agent_no].ai.behavior_update_time = 10.0f;
		warband->cur_mission->agents[agent->horse_agent_no].ai.control.actions_2 = 0;
		warband->cur_mission->agents[agent->horse_agent_no].ai.behavior_update_timer.update();
	}

	if (horse_agent_no < 0)
	{
		agent->horse_agent_no = -1;
	}
	else if (warband->cur_mission->agents.is_valid_index(horse_agent_no))
	{
		warband->cur_mission->agents[horse_agent_no].rider_agent_no = agent_no;
		agent->horse_agent_no = horse_agent_no;
	}
}

void AgentAiSetSimpleBehavior(WSEAgentOperationsContext *context)
{
	int agent_no, behavior, time;
	
	context->ExtractAgentNo(agent_no);
	context->ExtractValue(behavior);
	context->ExtractValue(time);

	if (time <= 0)
		time = 10000000;

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

	agent->set_ai_behavior(behavior);
	agent->ai.behavior_update_timer.update();
	agent->ai.behavior_update_time = (float)time;
}

void AgentAccelerate(WSEAgentOperationsContext *context)
{
	int agent_no, preg, time;
	
	context->ExtractAgentNo(agent_no);
	context->ExtractRegister(preg);
	context->ExtractValue(time);

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

	agent->movement_flags &= ~0x1;
	agent->acceleration += warband->basic_game.position_registers[preg].o;

	if (time)
		agent->movement_timer.increase((float)time / warband->basic_game.fixed_point_multiplier);
}

void AgentSetItemSlotModifier(WSEAgentOperationsContext *context)
{
	int agent_no, slot_no, modifier_no;
	
	context->ExtractAgentNo(agent_no);
	context->ExtractBoundedValue(slot_no, 0, NUM_ITEM_SLOTS);
	context->ExtractItemModifierNo(modifier_no);

	warband->cur_mission->agents[agent_no].items[slot_no].set_modifier(modifier_no);
}

void AgentBodyMetaMeshSetVertexKeysTimePoint(WSEAgentOperationsContext *context)
{
	int agent_no, body_meta_mesh, value;

	context->ExtractAgentNo(agent_no);
	context->ExtractValue(body_meta_mesh);
	context->ExtractValue(value);

	if (body_meta_mesh < wb::bmm_head || body_meta_mesh > wb::bmm_name)
		return;

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

#if !defined WARBAND_DEDICATED
	if (!agent->body_meta_meshes[body_meta_mesh])
		return;

	agent->body_meta_meshes[body_meta_mesh]->set_mesh_vertex_anim_frame_time((float)value);
#endif
}

void AgentBodyMetaMeshSetVisibility(WSEAgentOperationsContext *context)
{
	int agent_no, body_meta_mesh;
	bool visibility;

	context->ExtractAgentNo(agent_no);
	context->ExtractValue(body_meta_mesh);
	context->ExtractBoolean(visibility);

	if (body_meta_mesh < wb::bmm_head || body_meta_mesh > wb::bmm_name)
		return;

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

#if defined WARBAND
	if (!agent->body_meta_meshes[body_meta_mesh])
		return;

	agent->body_meta_meshes[body_meta_mesh]->set_visibility_flags(visibility ? 0xFFFF : 0x2000);
#endif
}

void AgentSetPersonalAnimation(WSEAgentOperationsContext *context)
{
	int agent_no, agent_anim_no, new_anim_no;

	context->ExtractAgentNo(agent_no);
	context->ExtractAnimationNo(agent_anim_no);
	context->ExtractAnimationNo(new_anim_no);

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

	if (WSE->Mission.m_agents_personal_action_manager.find(agent_no) == WSE->Mission.m_agents_personal_action_manager.end())
	{
		WSE->Mission.m_agents_personal_action_manager[agent_no].num_actions = warband->action_manager.num_actions;
		WSE->Mission.m_agents_personal_action_manager[agent_no].actions = new wb::action[warband->action_manager.num_actions];
		for (int i = 0; i < warband->action_manager.num_actions; ++i)
		{
			WSE->Mission.m_agents_personal_action_manager[agent_no].actions[i] = warband->action_manager.actions[i];
			WSE->Mission.m_agents_personal_animations[agent_no][i] = i;
		}
	}

	agent->action_set = &WSE->Mission.m_agents_personal_action_manager[agent_no];
	WSE->Mission.m_agents_personal_action_manager[agent_no].actions[agent_anim_no] = warband->action_manager.actions[new_anim_no];
	WSE->Mission.m_agents_personal_animations[agent_no][agent_anim_no] = new_anim_no;
}

int AgentGetPersonalAnimation(WSEAgentOperationsContext *context)
{
	int agent_no, anim_no;

	context->ExtractAgentNo(agent_no);
	context->ExtractAnimationNo(anim_no);

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

	if (WSE->Mission.m_agents_personal_action_manager.find(agent_no) == WSE->Mission.m_agents_personal_action_manager.end())
	{
		return anim_no;
	}

	return WSE->Mission.m_agents_personal_animations[agent_no][anim_no];
}

void AgentSetDefaultAnimations(WSEAgentOperationsContext *context)
{
	int agent_no;

	context->ExtractAgentNo(agent_no);

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

	if (WSE->Mission.m_agents_personal_action_manager.find(agent_no) != WSE->Mission.m_agents_personal_action_manager.end())
	{
		for (int i = 0; i < warband->action_manager.num_actions; ++i)
		{
			WSE->Mission.m_agents_personal_action_manager[agent_no].actions[i] = warband->action_manager.actions[i];
			WSE->Mission.m_agents_personal_animations[agent_no][i] = i;
		}
	}
}

void AgentCancelCurrentAnimation(WSEAgentOperationsContext *context)
{
	int agent_no, channel_no;

	context->ExtractAgentNo(agent_no);
	context->ExtractBoundedValue(channel_no, 0, 2);

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

	agent->action_channels[channel_no].action_no = -1;
	agent->action_channels[channel_no].next_action_no = -1;
}

void AgentAddStun(WSEAgentOperationsContext *context)
{
	int agent_no, duration;

	context->ExtractAgentNo(agent_no);
	context->ExtractValue(duration);

	if (duration >= 0)
	{
		wb::agent *agent = &warband->cur_mission->agents[agent_no];

		agent->add_stun(duration / (float)1000);
	}
}

void AgentBodyMetaMeshDeformInRange(WSEAgentOperationsContext *context)
{
	int agent_no, body_meta_mesh, startFrame, endFrame, duration;

	context->ExtractAgentNo(agent_no);
	context->ExtractValue(body_meta_mesh);
	context->ExtractValue(startFrame);
	context->ExtractValue(endFrame);
	context->ExtractValue(duration);

	if (body_meta_mesh < wb::bmm_head || body_meta_mesh > wb::bmm_name)
		return;

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

#if !defined WARBAND_DEDICATED
	if (!agent->body_meta_meshes[body_meta_mesh])
		return;

	agent->body_meta_meshes[body_meta_mesh]->start_deform_animation(1, (float)startFrame, (float)endFrame, (float)duration * 0.001f);
#endif
}

void AgentBodyMetaMeshDeformInCycleLoop(WSEAgentOperationsContext *context)
{
	int agent_no, body_meta_mesh, startFrame, endFrame, duration;

	context->ExtractAgentNo(agent_no);
	context->ExtractValue(body_meta_mesh);
	context->ExtractValue(startFrame);
	context->ExtractValue(endFrame);
	context->ExtractValue(duration);

	if (body_meta_mesh < wb::bmm_head || body_meta_mesh > wb::bmm_name)
		return;

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

#if !defined WARBAND_DEDICATED
	if (!agent->body_meta_meshes[body_meta_mesh])
		return;

	agent->body_meta_meshes[body_meta_mesh]->start_deform_animation(2, (float)startFrame, (float)endFrame, (float)duration * 0.001f);
#endif
}

int AgentBodyMetaMeshGetCurrentDeformProgress(WSEAgentOperationsContext *context)
{
	int agent_no, body_meta_mesh;

	context->ExtractAgentNo(agent_no);
	context->ExtractValue(body_meta_mesh);

	if (body_meta_mesh < wb::bmm_head || body_meta_mesh > wb::bmm_name)
		return -1;

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

#if !defined WARBAND_DEDICATED
	if (!agent->body_meta_meshes[body_meta_mesh])
		return -1;

	return (int)(agent->body_meta_meshes[body_meta_mesh]->get_current_deform_animation_progress() * 100.0f);
#else
	return -1;
#endif
}

int AgentBodyMetaMeshGetCurrentDeformFrame(WSEAgentOperationsContext *context)
{
	int agent_no, body_meta_mesh;

	context->ExtractAgentNo(agent_no);
	context->ExtractValue(body_meta_mesh);

	if (body_meta_mesh < wb::bmm_head || body_meta_mesh > wb::bmm_name)
		return -1;

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

#if !defined WARBAND_DEDICATED
	if (!agent->body_meta_meshes[body_meta_mesh])
		return -1;

	return rglRound(agent->body_meta_meshes[body_meta_mesh]->get_mesh_vertex_anim_frame_time());
#else
	return -1;
#endif
}

void AgentSetFootstepSound(WSEAgentOperationsContext *context)
{
	int agent_no, type, sound_no;

	context->ExtractAgentNo(agent_no);
	context->ExtractBoundedValue(type, 0, 5);
	context->ExtractValue(sound_no);

	if (sound_no != -1 && (sound_no < 0 || sound_no >= warband->sound_manager.num_sounds) && !warband->config.disable_sound)
		context->ScriptError("invalid sound no %d", sound_no);

	WSE->Mission.m_agent_additional_properties[agent_no].footstep_sounds[type] = sound_no;
}

__int64 AgentGetHorseRotationVelocity(WSEAgentOperationsContext *context)
{
	int agent_no;

	context->ExtractAgentNo(agent_no);

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

	return rglRound64(agent->horse_turn_speed * warband->basic_game.fixed_point_multiplier);
}

int AgentGetCurrentVerticalSpeed(WSEAgentOperationsContext *context)
{
	int agent_no;

	context->ExtractAgentNo(agent_no);

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

	return rglRound(agent->speed.y * 100.0f);
}

void AgentSetCurrentVerticalSpeed(WSEAgentOperationsContext *context)
{
	int agent_no, value;

	context->ExtractAgentNo(agent_no);
	context->ExtractValue(value);

	wb::agent *agent = &warband->cur_mission->agents[agent_no];

	agent->speed.y = value / 100.0f;

	if (agent->type == wb::at_horse)
	{
		agent->walk_state &= ~wb::hws_movement_mask;

		if (agent->speed.y > 0.0f)
			agent->walk_state |= wb::hws_accelerating;
		else if (agent->speed.y < 0.0f)
			agent->walk_state |= wb::hws_decelerating;
	}
}

void AgentSetTriggerDisabled(WSEAgentOperationsContext *context)
{
	int agent_no, trigger_no;
	bool value;

	context->ExtractAgentNo(agent_no);
	context->ExtractValue(trigger_no);
	context->ExtractBoolean(value);

	WSE->Mission.m_agent_additional_properties[agent_no].SetTriggerDisabled(trigger_no, value);
}

bool AgentIsTriggerDisabled(WSEAgentOperationsContext *context)
{
	int agent_no, trigger_no;

	context->ExtractAgentNo(agent_no);
	context->ExtractValue(trigger_no);

	return WSE->Mission.m_agent_additional_properties[agent_no].IsTriggerDisabled(trigger_no);
}

WSEAgentOperationsContext::WSEAgentOperationsContext() : WSEOperationContext("agent", 3300, 3399)
{
}

void WSEAgentOperationsContext::OnLoad()
{
	ReplaceOperation(1743, "agent_set_animation_progress", AgentSetAnimationProgress, Both, None, 2, 3,
		"Sets <0>'s channel <2> animation progress to <1>",
		"agent_no", "value_fixed_point", "channel_no");

	DefineOperation(1748, "agent_set_scripted_destination_no_attack", WSE2Extended, 2, 4,
		"Same as (agent_set_scripted_destination), but the <0> will not attack his enemies. Set <3> to 1 to save resources",
		"agent_no", "position_register_no", "auto_set_z_to_ground_level", "no_rethink");

	DefineOperation(1756, "agent_get_attached_scene_prop", Lhs | WSE2Extended, 2, 3,
		"Stores scene prop instance which is attached to the <1>, or -1 if there isn't any into <0>. (<2>: 0-3)",
		"destination", "agent_no", "attached_prop_index");

	DefineOperation(1757, "agent_set_attached_scene_prop", WSE2Extended, 2, 5,
		"Attaches the specified <1> to the <0>. (<2>: 0-3)",
		"agent_no", "prop_instance_no", "attached_prop_index", "bone_no", "use_bone_rotation");

	DefineOperation(1758, "agent_set_attached_scene_prop_x", WSE2Extended, 2, 3,
		"Offsets the position of the attached scene prop in relation to <0>, in centimeters, along the X axis (left/right). (<2>: 0-3)",
		"agent_no", "value", "attached_prop_index");

	DefineOperation(1759, "agent_set_attached_scene_prop_z", WSE2Extended, 2, 3,
		"Offsets the position of the attached scene prop in relation to <0>, in centimeters, along the Z axis (down/up). (<2>: 0-3)",
		"agent_no", "value", "attached_prop_index");

	DefineOperation(1809, "agent_set_attached_scene_prop_y", WSE2Extended, 2, 3,
		"Offsets the position of the attached scene prop in relation to <0>, in centimeters, along the Y axis (backwards/forward). (<2>: 0-3)",
		"agent_no", "value", "attached_prop_index");

	ReplaceOperation(1825, "agent_get_ammo_for_slot", AgentGetItemSlotAmmo, Both, Lhs | Undocumented, 3, 3,
		"Stores <1>'s <2> ammo count into <0>",
		"destination", "agent_no", "item_slot_no");

	ReplaceOperation(1977, "agent_get_item_cur_ammo", AgentGetItemSlotAmmo, Both, Lhs | Undocumented, 3, 3,
		"Stores <1>'s <2> ammo count into <0>",
		"destination", "agent_no", "item_slot_no");

	ReplaceOperation(2065, "agent_get_damage_modifier", AgentGetDamageModifier, Both, Lhs | Undocumented, 2, 2,
		"Stores <1>'s damage modifier into <0>",
		"destination", "agent_no");

	ReplaceOperation(2066, "agent_get_accuracy_modifier", AgentGetAccuracyModifier, Both, Lhs | Undocumented, 2, 2,
		"Stores <1>'s accuracy modifier into <0>",
		"destination", "agent_no");

	ReplaceOperation(2067, "agent_get_speed_modifier", AgentGetSpeedModifier, Both, Lhs | Undocumented, 2, 2,
		"Stores <1>'s speed modifier into <0>",
		"destination", "agent_no");

	ReplaceOperation(2068, "agent_get_reload_speed_modifier", AgentGetReloadSpeedModifier, Both, Lhs | Undocumented, 2, 2,
		"Stores <1>'s reload speed modifier into <0>",
		"destination", "agent_no");

	ReplaceOperation(2069, "agent_get_use_speed_modifier", AgentGetUseSpeedModifier, Both, Lhs | Undocumented, 2, 2,
		"Stores <1>'s use speed modifier into <0>",
		"destination", "agent_no");

	RegisterOperation("agent_get_item_modifier", AgentGetItemModifier, Both, Lhs, 2, 2,
		"Stores <1>'s horse item modifier (-1 if agent is not a horse) into <0>",
		"destination", "agent_no");

	RegisterOperation("agent_get_item_slot_modifier", AgentGetItemSlotModifier, Both, Lhs, 3, 3,
		"Stores <1>'s <2> modifier into <0>",
		"destination", "agent_no", "item_slot_no");

	RegisterOperation("agent_get_animation_progress", AgentGetAnimationProgress, Both, Lhs, 2, 3,
		"Stores <1>'s channel <2> animation progress (in %%) into <0>",
		"destination", "agent_no", "channel_no");

	RegisterOperation("agent_get_dna", AgentGetDna, Both, Lhs, 2, 2,
		"Stores <1>'s dna into <0>",
		"destination", "agent_no");

	RegisterOperation("agent_get_ground_scene_prop", AgentGetGroundSceneProp, Both, Lhs, 2, 2,
		"Stores the prop instance on which <1> is standing into <0>",
		"destination", "agent_no");

	RegisterOperation("agent_set_item_slot_ammo", AgentSetItemSlotAmmo, Both, None, 3, 3,
		"Sets <0>'s <1> ammo count to <2>",
		"agent_no", "item_slot_no", "value");

	RegisterOperation("agent_get_item_slot_hit_points", AgentGetItemSlotHitPoints, Both, Lhs, 3, 3,
		"Stores <1>'s <2> shield hitpoints into <0>",
		"destination", "agent_no", "item_slot_no");

	RegisterOperation("agent_set_item_slot_hit_points", AgentSetItemSlotHitPoints, Both, None, 3, 3,
		"Sets <0>'s <1> shield hitpoints to <2>",
		"agent_no", "item_slot_no", "value");

	RegisterOperation("agent_get_wielded_item_slot_no", AgentGetWieldedItemSlotNo, Both, Lhs, 2, 3,
		"Stores <1>'s wielded item slot for <2> into <0>",
		"destination", "agent_no", "hand_no");
	/*
	RegisterOperation("agent_get_bone_position", AgentGetBonePosition, Both, None, 3, 3,
		"Stores <1>'s <2> position into <0>",
		"position_register", "agent_no", "bone_no");
	*/
	RegisterOperation("agent_get_scale", AgentGetScale, Both, Lhs, 2, 2,
		"Stores <1>'s scale into <0>",
		"destination_fixed_point", "agent_no");

	RegisterOperation("agent_set_forced_lod", AgentSetForcedLod, Client, None, 2, 2,
		"Forces <0>'s LOD level to <1> (0 = auto)",
		"agent_no", "lod_level");

	RegisterOperation("agent_get_item_slot_flags", AgentGetItemSlotFlags, Both, Lhs, 3, 3,
		"Stores <1>'s <2> item slot flags into <0>",
		"destination", "agent_no", "item_slot_no");

	RegisterOperation("agent_ai_get_move_target_position", AgentAiGetMoveTargetPosition, Both, None, 2, 2,
		"Stores <1>'s move target position agent into <0>",
		"position_register", "agent_no");

	RegisterOperation("agent_set_horse", AgentSetHorse, Both, None, 2, 2,
		"Sets <0>'s horse to <1> (-1 for no horse)",
		"agent_no", "horse_agent_no");

	RegisterOperation("agent_ai_set_simple_behavior", AgentAiSetSimpleBehavior, Both, None, 2, 3,
		"Sets <0>'s behavior to <1> and guarantees it won't be changed for <2> seconds. If <2> is not specified or <= 0, it won't be changed until agent_force_rethink is called",
		"agent_no", "simple_behavior", "guaranteed_time");

	RegisterOperation("agent_accelerate", AgentAccelerate, Both, None, 2, 3,
		"Uses x, y, z components of <1> to apply acceleration to <0>. Specify <2> for ghosting time",
		"agent_no", "position_register_no", "movement_timer_fixed_point");

	RegisterOperation("agent_set_item_slot_modifier", AgentSetItemSlotModifier, Both, None, 3, 3,
		"Sets <0>'s <1> modifier to <2>",
		"agent_no", "item_slot_no", "item_modifier_no");

	RegisterOperation("agent_body_meta_mesh_set_vertex_keys_time_point", AgentBodyMetaMeshSetVertexKeysTimePoint, Client, None, 3, 3,
		"Sets <0>'s <1> vertex keys time point to <2>",
		"agent_no", "body_meta_mesh", "time_point");

	RegisterOperation("agent_body_meta_mesh_set_visibility", AgentBodyMetaMeshSetVisibility, Client, None, 3, 3,
		"Shows (<2> = 1) or hides (<2> = 0) <0>'s <1>",
		"agent_no", "body_meta_mesh", "value");

	RegisterOperation("agent_set_personal_animation", AgentSetPersonalAnimation, Both, None, 3, 3,
		"Replaces <0>'s default <1> to personal <2>",
		"agent_no", "anim_no", "anim_no");

	RegisterOperation("agent_get_personal_animation", AgentGetPersonalAnimation, Both, Lhs, 3, 3,
		"Stores <1>'s personal <2> into <0>",
		"destination", "agent_no", "anim_no");

	RegisterOperation("agent_set_default_animations", AgentSetDefaultAnimations, Both, None, 1, 1,
		"Removes <0>'s personal animations",
		"agent_no");

	RegisterOperation("agent_cancel_current_animation", AgentCancelCurrentAnimation, Both, None, 2, 2,
		"Cancels <0>'s channel <2> animation",
		"agent_no", "channel_no");

	RegisterOperation("agent_get_ranged_damage_modifier", AgentGetRangedDamageModifier, Both, Lhs, 2, 2,
		"Stores <1>'s ranged damage modifier into <0>",
		"destination", "agent_no");

	RegisterOperation("agent_add_stun", AgentAddStun, Both, None, 2, 2,
		"Adds stun to <0> for <1> milliseconds",
		"agent_no", "duration");

	RegisterOperation("agent_body_meta_mesh_deform_in_range", AgentBodyMetaMeshDeformInRange, Client, None, 5, 5,
		"Animates <0>'s <1> from <2> to <3> within the specified <4> (in milliseconds)",
		"agent_no", "body_meta_mesh", "start_frame", "end_frame", "time_period");

	RegisterOperation("agent_body_meta_mesh_deform_in_cycle_loop", AgentBodyMetaMeshDeformInCycleLoop, Client, None, 5, 5,
		"Performs looping animation of  <0>'s <1> from <2> to <3> and within the specified <4> (in milliseconds)",
		"agent_no", "body_meta_mesh", "start_frame", "end_frame", "time_period");

	RegisterOperation("agent_body_meta_mesh_get_current_deform_progress", AgentBodyMetaMeshGetCurrentDeformProgress, Client, Lhs, 3, 3,
		"Stores <1>'s <2> deform progress percentage value between 0 and 100 if animation is still in progress into <0>. Returns 100 otherwise",
		"destination", "agent_no", "body_meta_mesh");

	RegisterOperation("agent_body_meta_mesh_get_current_deform_frame", AgentBodyMetaMeshGetCurrentDeformFrame, Client, Lhs, 3, 3,
		"Stores <1>'s <2> current deform frame, rounded to nearest integer value, into <0>",
		"destination", "agent_no", "body_meta_mesh");

	RegisterOperation("agent_set_footstep_sound", AgentSetFootstepSound, Both, None, 3, 3,
		"Sets <0>'s footstep <2> for <1>. For human type: 0 - water, 1 - indoors, 2 - outdoors. For horse type: 0 - water, 1 - walk, 2 - trot, 3 - canter, 4 - gallop. For mute use sound_no = -1",
		"agent_no", "type", "sound_no");

	RegisterOperation("agent_get_horse_rotation_velocity", AgentGetHorseRotationVelocity, Both, Lhs, 2, 2,
		"Stores <1>'s horse rotation velocity into <0>",
		"destination_fixed_point", "agent_no");

	RegisterOperation("agent_get_current_vertical_speed", AgentGetCurrentVerticalSpeed, Both, Lhs, 2, 2,
		"Stores <1>'s current vertical speed into <0> (in centimeters per second)",
		"destination", "agent_no");

	RegisterOperation("agent_set_current_vertical_speed", AgentSetCurrentVerticalSpeed, Both, None, 2, 2,
		"Sets <0>'s current vertical speed to <1> (in centimeters per second)",
		"agent_no", "value");

	RegisterOperation("agent_get_position_in_group", nullptr, Both, WSE2, 2, 2,
		"Stores <1>'s position in group into <0>",
		"position_register", "agent_no");

	RegisterOperation("agent_get_current_ai_mesh_face_group", nullptr, Both, Lhs | WSE2, 2, 2,
		"Stores <1>'s current ai mesh face group into <0>",
		"destination", "agent_no");

	RegisterOperation("agent_set_time_speed_multiplier", nullptr, Both, WSE2, 2, 2,
		"Sets <0>'s time speed multiplier to <1>",
		"agent_no", "value_fixed_point");

	RegisterOperation("agent_get_time_speed_multiplier", nullptr, Both, Lhs | WSE2, 2, 2,
		"Stores <1>'s time speed multiplier into <0>",
		"destination_fixed_point", "agent_no");

	RegisterOperation("agent_kick", nullptr, Both, WSE2, 1, 1,
		"AI <0> performs kick",
		"agent_no");

	RegisterOperation("agent_set_dropped_items_prune_time", nullptr, Both, WSE2, 2, 2,
		"Sets <0>'s dropped items prune time to <1>",
		"agent_no", "value");

	RegisterOperation("agent_set_missile_items_prune_time", nullptr, Both, WSE2, 2, 2,
		"Sets <0>'s missile items prune time to <1>",
		"agent_no", "value");

	RegisterOperation("agent_set_action_speed_modifier", nullptr, Both, WSE2, 2, 2,
		"Sets <0>'s action speed modifier to <1>",
		"agent_no", "value");

	RegisterOperation("agent_get_action_speed_modifier", nullptr, Both, Lhs | WSE2, 2, 2,
		"Stores <1>'s action speed modifier into <0>",
		"destination", "agent_no");

	RegisterOperation("agent_set_left_hand_weapon_collision", nullptr, Both, WSE2, 2, 2,
		"Enables or disables <0>'s left hand weapon collision",
		"agent_no", "value");

	RegisterOperation("agent_ai_set_can_weapon_switch", nullptr, Both, WSE2, 2, 2,
		"Enables or disables <0>'s weapon switching for ai",
		"agent_no", "value");

	RegisterOperation("agent_ai_set_can_fight", nullptr, Both, WSE2, 2, 2,
		"Enables or disables <0>'s engaging enemy for ai",
		"agent_no", "value");

	RegisterOperation("agent_fade_out_advanced", nullptr, Both, WSE2, 2, 2,
		"Makes the <0> disappear within specified time <1>. The agent is not deleted, but made invisible.",
		"agent_no", "value_fixed_point");

	RegisterOperation("agent_fade_in_advanced", nullptr, Both, WSE2, 2, 2,
		"Makes the <0> reappear within specified time <1>.",
		"agent_no", "value_fixed_point");

	RegisterOperation("agent_set_voice_sound", nullptr, Both, WSE2, 3, 3,
		"Sets <0>'s voice <2> for <1>. For human type: check header_skins.py. For horse only 0 (neigh). For mute use sound_no = -1",
		"agent_no", "type", "sound_no");

	RegisterOperation("agent_set_enable_tilt", nullptr, Both, WSE2, 2, 2,
		"Enables or disables <0>'s tilt (for horse)",
		"agent_no", "value");

	RegisterOperation("agent_set_rider_rotation_angles", nullptr, Both, WSE2, 4, 4,
		"Sets <0>'s rider rotation for <1> to <2> and <3>. For <1>: check amf_rider_rot flags from header_animations.py. From 0 to 11: 0 - without flag, 1 - for bow, etc.",
		"agent_no", "rotation_type", "right_side_angle_fixed_point", "left_side_angle_fixed_point");

	RegisterOperation("agent_get_rider_rotation_angles", nullptr, Both, Lhs | WSE2, 4, 4,
		"Stores <1>'s rider rotation angle for <2> and <3> into <0>. Side: 0 - right, 1 - left.",
		"destination_fixed_point", "agent_no", "rotation_type", "side");

	RegisterOperation("agent_set_default_rider_rotation_angles", nullptr, Both, WSE2, 1, 1,
		"Sets <0>'s default rider rotation angles.",
		"agent_no");

	RegisterOperation("agent_ai_set_can_aim", nullptr, Both, WSE2, 2, 2,
		"Enables or disables <0>'s ranged aiming (ballistic arc computation) for ai. When disabled, ranged agents look straight at the target instead of aiming upward.",
		"agent_no", "value");

	RegisterOperation("agent_set_can_multihit", nullptr, Both, WSE2, 2, 3,
		"Enables or disables <0>'s  melee attacks to hit multiple enemies in a single swing, applying damage to every valid target intersecting the weapon's hitbox. Each target is hit at most once per swing. Attacks can still be blocked. If the agent is using a crush-through-block weapon, the swing will bypass blocks under the normal crush-through rules and continue past blocked defenders. Optional <2> caps the number of distinct agents that can be damaged in a single swing (0 = unlimited, default). Must be set on the server side in multiplayer.",
		"agent_no", "value", "max_targets");

	RegisterOperation("agent_has_multihit", nullptr, Both, Cf | WSE2, 1, 1,
		"Fails if the <0> has multi-hit disabled.",
		"agent_no");

	RegisterOperation("agent_set_crush_through", nullptr, Both, WSE2, 2, 2,
		"Makes all <0>'s attacks function like itp_crush_through if <1> set to 1, like itp_crush_through_any_direction if <1> set to 2, else native functionality.",
		"agent_no", "value");

	RegisterOperation("agent_get_crush_through", nullptr, Both, Lhs | WSE2, 2, 2,
		"Returns 1 if <1> is set to itp_crush_through functionality, returns 2 if set to itp_crush_through_any_direction functionality, else returns 0.",
		"destination", "agent_no");

	RegisterOperation("agent_set_trigger_disabled", AgentSetTriggerDisabled, Both, None, 3, 3,
		"Disables (<2>=1) or enables (<2>=0) firing of <1> for <0>. Supported triggers: ti_on_agent_turn, ti_on_agent_fill_collision_capsule (WSE2), ti_on_agent_fill_movement_capsule (WSE2), ti_on_agent_footstep_sound_played.",
		"agent_no", "trigger_id", "value");

	RegisterOperation("agent_is_trigger_disabled", AgentIsTriggerDisabled, Both, Cf, 2, 2,
		"Fails if <1> is enabled for <0>. Supported triggers: ti_on_agent_turn, ti_on_agent_fill_collision_capsule (WSE2), ti_on_agent_fill_movement_capsule (WSE2), ti_on_agent_footstep_sound_played.",
		"agent_no", "trigger_id");

	RegisterOperation("agent_set_can_piercing", nullptr, Both, WSE2, 2, 3,
		"Enables or disables <0>'s ranged projectiles (arrows, bolts, thrown weapons) to pierce through enemies instead of stopping on the first hit. Each agent is hit at most once per projectile. Shield blocks, friendly hits, scene geometry and mission objects still stop the projectile. Optional <2> caps the number of distinct agents (including horses) that a single projectile can damage (0 = unlimited, default). Must be set on the server side in multiplayer.",
		"agent_no", "value", "max_targets");

	RegisterOperation("agent_has_piercing", nullptr, Both, Cf | WSE2, 1, 1,
		"Fails if the <0> has piercing projectiles disabled.",
		"agent_no");

	RegisterOperation("agent_set_bone_rotation", nullptr, Both, WSE2, 3, 4,
		"Rotates <0>'s <1> by the rotation of <2>, given in the agent's own frame (x - right, y - forward, z - up) and applied at the bone's origin; the bones below it follow. It adds to the engine's own turn of the bone, such as the bend for looking up and down. Setting it again replaces the previous rotation for that bone; a rotation of zero removes it. <3> blends from the current rotation (default 0 - at once). Hitboxes and the point missiles are shot from follow the bones. Local to the machine it is called on: in multiplayer call it on the server (hitboxes) and on every client (what players see).",
		"agent_no", "bone_no", "position_register", "blend_time_ms");

	RegisterOperation("agent_clear_bone_rotations", nullptr, Both, WSE2, 1, 2,
		"Removes every rotation set with agent_set_bone_rotation from <0>, blending back over <1> (default 0 - at once). Local to the machine it is called on.",
		"agent_no", "blend_time_ms");

	RegisterOperation("agent_add_view_rotation", nullptr, Both, WSE2, 3, 4,
		"Turns the view of the player controlling <0> by <1> degrees (positive - up) and <2> degrees (positive - left), spread over <3> (default 0 - at once). Calls that overlap add up. Aim and look direction follow the view. In multiplayer call it on the server. A multiplayer client's own call does nothing, so a client's scripts cannot use it to aim.",
		"agent_no", "pitch_fixed_point", "yaw_fixed_point", "duration_ms");
}
