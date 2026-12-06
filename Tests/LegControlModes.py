"""Run with UnrealEditor -ExecCmds="py <this file>"; never saves assets."""
import json
import pathlib
import traceback
import unreal as u

report_path = pathlib.Path(u.Paths.project_saved_dir()) / 'Tests' / 'LegControlModes.json'
report = {'checks': []}
age = 0.0
frames = 0
finished = False


def finish(error=None):
    global finished
    finished = True
    if error:
        report['error'] = error
    report_path.parent.mkdir(parents=True, exist_ok=True)
    report_path.write_text(json.dumps(report, indent=2), encoding='utf-8')
    u.log('QUAD_LEG_MODES_' + ('FAIL' if error else 'PASS') + ' ' + str(report))
    u.unregister_slate_post_tick_callback(handle)
    u.SystemLibrary.quit_editor()


def tick(dt):
    global age, frames
    age += dt
    if age > 90:
        finish('Timed out waiting for the PIE pawn')
        return
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_game_world()
    pc = u.GameplayStatics.get_player_controller(world, 0) if world else None
    pawn = pc.get_controlled_pawn() if pc else None
    if world and not pawn:
        pawn = next((a for a in u.GameplayStatics.get_all_actors_of_class(world, u.Pawn)
                     if a.get_component_by_class(u.QuadFootStepComponent)), None)
        if pc and pawn:
            pc.possess(pawn)
    if not pawn:
        return
    frames += 1
    if frames < 25:
        return
    try:
        pawn.set_actor_tick_enabled(False)
        mesh = pawn.get_component_by_class(u.SkeletalMeshComponent)
        step = pawn.get_component_by_class(u.QuadFootStepComponent)
        assert step and mesh
        report['pawn'] = pawn.get_class().get_name()
        imc = u.load_asset('/Game/QuadConfig/Input/IMC_QuadGuy')
        report['existing_mappings'] = [str(m.key.get_editor_property('key_name')) for m in imc.get_editor_property('mappings')]
        origin = mesh.get_world_location()
        assert step.initialize_foot_steps(mesh)
        contacts = [step.get_leg_pose(i)[1] for i in range(4)]
        normal = step.get_leg_pose(0)[2]
        tangent = u.Vector(0, 1, 0)
        if abs(tangent.dot(normal)) > .9:
            tangent = u.Vector(1, 0, 0)
        tangent = (tangent - normal * tangent.dot(normal)).normal()
        basis = u.MathLibrary.make_rot_from_xz(tangent, normal)
        fixtures = iter(sorted((a for a in u.GameplayStatics.get_all_actors_of_class(world, u.StaticMeshActor)
                                if a.get_actor_label().startswith('LegControlTestFixture')),
                               key=lambda a: a.get_actor_label()))
        blocks = []

        def block(center, extent):
            actor = next(fixtures)
            actor.set_actor_location_and_rotation(center, basis, False, True)
            actor.set_actor_scale3d(extent / 50.0)
            blocks.append(actor)
            return actor

        def setup(case, pads=False):
            shift = normal * (3000 + case * 2500)
            mesh.set_world_location(origin + shift, False, True)
            anchors = [contact + shift for contact in contacts]
            if pads:
                for anchor in anchors:
                    block(anchor - normal * 12, u.Vector(18, 18, 12))
            else:
                block(sum(anchors, u.Vector()) / 4 - normal * 12, u.Vector(850, 850, 12))
            assert step.initialize_foot_steps(mesh)
            return anchors

        def advance(count=1):
            for _ in range(count):
                step.advance_foot_step(1 / 60, 30, 140, 3, 145)

        def phase():
            return step.get_editor_property('phase')

        def mode():
            return step.get_editor_property('control_mode')

        def press(leg):
            step.handle_leg_control_button(leg, True)

        def release(leg):
            step.handle_leg_control_button(leg, False)

        def check(name, condition):
            assert condition, (name, str(phase()), step.get_active_leg_id(), step.get_control_mode_label(),
                               step.get_editor_property('lift_diagnostic'))
            report['checks'].append(name)

        setup(0)
        step.cycle_control_mode()
        advance()
        check('cycle_to_direct', mode() == u.QuadLegControlMode.DIRECT_BUTTONS)
        for leg in range(4):
            press(leg)
            advance(70)
            check('direct_lift_' + str(leg), phase() == u.QuadFootPhase.AIMING and step.get_active_leg_id() == leg)
            check('one_swing_leg_' + str(leg), sum(step.get_leg_pose(i)[3] == 0 for i in range(4)) == 1)
            release(leg)
            advance(70)
            check('direct_land_' + str(leg), phase() == u.QuadFootPhase.PLANTED and step.get_active_leg_id() == -1)

        press(0)
        advance(70)
        press(3)
        advance(1)
        release(0)
        advance(100)
        check('overlap_handoff_to_RU', step.get_active_leg_id() == 3 and phase() == u.QuadFootPhase.AIMING)
        release(3)
        advance(80)
        press(1)
        advance(2)
        release(1)
        advance(100)
        check('release_during_raise_lands', step.get_active_leg_id() == -1 and phase() == u.QuadFootPhase.PLANTED)

        step.cycle_control_mode()
        advance()
        check('cycle_to_sequential_without_lifting', mode() == u.QuadLegControlMode.SEQUENTIAL and step.get_active_leg_id() == -1)
        # Last controlled leg was LD=1; RB goes clockwise to LU=0.
        press(2)
        advance(70)
        check('sequence_remembers_last_leg', step.get_active_leg_id() == 0 and phase() == u.QuadFootPhase.AIMING)
        press(2)
        advance()
        press(2)
        advance(120)
        check('continuous_RB_skips_RU_and_lifts_RD', step.get_active_leg_id() == 2 and phase() == u.QuadFootPhase.AIMING)
        press(3)
        advance(80)
        check('RT_only_plants', phase() == u.QuadFootPhase.PLANTED and step.get_active_leg_id() == -1)
        press(1)
        advance(70)
        check('LB_reverses_from_last_leg', step.get_active_leg_id() == 3)
        step.cycle_control_mode()
        advance()
        check('mode_waits_for_landing', mode() == u.QuadLegControlMode.SEQUENTIAL and step.get_editor_property('control_mode_change_pending'))
        advance(100)
        check('mode_switch_completes_after_landing', mode() == u.QuadLegControlMode.ALTERNATING_STICKS and step.get_active_leg_id() == -1)

        # Pads leave a real gap. Release over the gap, then steer back to a pad.
        setup(1, pads=True)
        step.cycle_control_mode()
        advance()
        leg = 1
        press(leg)
        advance(70)
        start_pose, contact, normal, *_ = step.get_leg_pose(leg)
        sole_local = u.MathLibrary.inverse_transform_location(start_pose, contact)
        camera = pawn.get_component_by_class(u.CameraComponent)
        right = camera.get_right_vector()
        right = (right - normal * right.dot(normal)).normal()
        up = normal.cross(right)
        if up.dot(camera.get_up_vector()) < 0:
            up *= -1
        motion = tangent * .5
        stick = u.Vector2D(motion.dot(right), -motion.dot(up))
        step.set_foot_aim_input(stick)
        advance(45)
        step.set_foot_aim_input(u.Vector2D())
        advance(2)
        check('real_gap_has_no_landing', not step.get_editor_property('candidate_valid'))
        release(leg)
        advance(30)
        check('release_over_gap_retains_control', step.get_active_leg_id() == leg and phase() == u.QuadFootPhase.AIMING)
        step.set_foot_aim_input(u.Vector2D(-stick.x, -stick.y))
        for _ in range(160):
            advance()
            if phase() == u.QuadFootPhase.LOWERING:
                break
        step.set_foot_aim_input(u.Vector2D())
        advance(80)
        check('return_to_support_lands_without_second_press', step.get_active_leg_id() == -1 and phase() == u.QuadFootPhase.PLANTED)
        finish()
    except Exception:
        finish(traceback.format_exc())


assert u.EditorLoadingAndSavingUtils.load_map('/Game/Levels/Testing_QuadRobot')
editor_actors = u.get_editor_subsystem(u.EditorActorSubsystem)
for i in range(5):
    fixture = editor_actors.spawn_actor_from_class(u.StaticMeshActor, u.Vector(999999, i * 300, 0))
    fixture.set_actor_label('LegControlTestFixture' + str(i))
    fixture.static_mesh_component.set_mobility(u.ComponentMobility.MOVABLE)
    fixture.static_mesh_component.set_static_mesh(u.load_asset('/Engine/BasicShapes/Cube'))
    fixture.static_mesh_component.set_collision_profile_name('BlockAll')
handle = u.register_slate_post_tick_callback(tick)
u.get_editor_subsystem(u.LevelEditorSubsystem).editor_play_simulate()
