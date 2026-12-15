"""PIE smoke check; run with -TestExit=QUAD_GRIP_SMOKE_. Never saves assets."""
import json
import pathlib
import traceback
import unreal as u

report_path = pathlib.Path(u.Paths.project_saved_dir()) / 'Tests' / 'GripInteractionSmoke.json'
report = {'map': '/Game/Levels/Testing_QuadFootInteraction', 'checks': []}
state = {'age': 0.0, 'frames': 0, 'finished': False}


def finish(error=None):
    if state['finished']:
        return
    state['finished'] = True
    if error:
        report['error'] = error
    report_path.parent.mkdir(parents=True, exist_ok=True)
    report_path.write_text(json.dumps(report, indent=2), encoding='utf-8')
    u.log('QUAD_GRIP_SMOKE_' + ('FAIL' if error else 'PASS'))
    u.unregister_slate_post_tick_callback(handle)


def tick(dt):
    try:
        state['age'] += dt
        if state['age'] > 60:
            finish('Timed out waiting for the interaction map PIE world')
            return
        world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_game_world()
        if not world:
            return
        state['frames'] += 1
        if state['frames'] < 120:
            return
        pawns = [actor for actor in u.GameplayStatics.get_all_actors_of_class(world, u.Pawn)
                 if actor.get_component_by_class(u.QuadFootStepComponent)]
        assert pawns, 'No Quad pawn in PIE'
        pawn = pawns[0]
        step = pawn.get_component_by_class(u.QuadFootStepComponent)
        interaction = pawn.get_component_by_class(u.QuadFootInteractionComponent)
        assert interaction, 'Missing foot interaction component'
        assert len(step.get_nominal_contacts()) == 4, 'Feet did not initialize'
        assert all(step.get_leg_pose(i) is not None for i in range(4))
        mechanisms = u.GameplayStatics.get_all_actors_of_class(world, u.QuadFootMechanism)
        plates = u.GameplayStatics.get_all_actors_of_class(world, u.QuadPressurePlate)
        kinds = sorted({str(actor.get_editor_property('kind')) for actor in mechanisms})
        assert len(kinds) == 4, ('Missing a mechanism kind', kinds)
        assert plates, 'Missing pressure plate'
        report.update(pawn=pawn.get_class().get_name(), mechanism_kinds=kinds,
                      mechanisms=len(mechanisms), pressure_plates=len(plates),
                      simulated_frames=state['frames'])
        report['checks'] = ['PIE pawn initialized four feet', 'interaction component present',
                            'slider, hinge, dial and detachable loaded', 'pressure plate loaded']
        finish()
    except Exception:
        finish(traceback.format_exc())


assert u.EditorLoadingAndSavingUtils.load_map(report['map'])
handle = u.register_slate_post_tick_callback(tick)
u.get_editor_subsystem(u.LevelEditorSubsystem).editor_play_simulate()
