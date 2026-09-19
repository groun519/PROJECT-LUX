"""Run in a disposable three-player listen-server PIE session; never saves assets.
Use -TurnDriverClient to exercise an autonomous owner instead of the host.
"""
import json
from pathlib import Path
import math
import time
import traceback
import unreal

CLIENT_DRIVER = '-TurnDriverClient' in unreal.SystemLibrary.get_command_line()
OUT = Path(unreal.Paths.project_saved_dir()) / 'Codex' / ('validate_fast_turn_' + ('client' if CLIENT_DRIVER else 'host') + '.json')
OUT.parent.mkdir(parents=True, exist_ok=True)
CHAR = unreal.load_class(None, '/Script/PROJECT_LUX.LuxCharacter')
COMP = unreal.load_class(None, '/Script/PROJECT_LUX.LuxViewBodyRotationComponent')
AIM = unreal.load_asset('/Game/LUX/Input/IA_Aim')
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
state = dict(phase='wait', started=time.monotonic(), samples=[], frame=0)
handle = None
unreal.EditorPythonScripting.set_keep_python_script_alive(True)

def norm(x): return (float(x) + 180.0) % 360.0 - 180.0

def setup(character):
    body = next(c for c in character.get_components_by_class(unreal.SkeletalMeshComponent)
                if c.get_name() == 'CharacterMesh0')
    body.set_editor_property('visibility_based_anim_tick_option',
                            unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
    return (character, body, character.get_component_by_class(COMP), body.get_anim_instance())

def sample(bundle):
    char, body, comp, anim = bundle
    montage = anim.get_current_active_montage()
    head = anim.get_editor_property('head_look_rotation')
    head_position = body.get_socket_location('head')
    return dict(body=comp.get_visual_body_yaw(), residual=comp.get_view_body_residual_yaw(),
                request=comp.get_turn_in_place_request_id(), active=comp.is_turn_in_place_active(),
                head_yaw=head.yaw,
                aim_weight=anim.get_editor_property('revolver_aim_weight'),
                ik_weight=anim.get_editor_property('weapon_arm_ik_weight'),
                montage_position=anim.montage_get_position(montage) if montage else None,
                montage=montage.get_name() if montage else None,
                montage_length=montage.get_play_length() if montage else 0,
                playing=anim.montage_is_playing(montage) if montage else False,
                foot_z=[body.get_socket_location(bone).z - char.get_actor_location().z for bone in ('foot_l', 'foot_r')],
                head_bone=[head_position.x, head_position.y, head_position.z])

def exit_editor():
    global handle
    if handle is not None:
        unreal.unregister_slate_pre_tick_callback(handle)
        handle = None
    unreal.EditorPythonScripting.set_keep_python_script_alive(False)
    unreal.SystemLibrary.execute_console_command(unreal.EditorLevelLibrary.get_editor_world(), 'QUIT_EDITOR')

def finish(error=None):
    with open(OUT, 'w', encoding='utf-8') as f:
        json.dump(dict(passed=error is None, error=error, samples=state['samples'],
                       worlds=state.get('worlds'), max_residual=state.get('max_residual'),
                       observed_montages=state.get('montages'), clips=state.get('clips'),
                       foot_ranges=state.get('foot_ranges'), completed_tail=state.get('completed_tail')), f, indent=2)
    state['phase'] = 'exit'
    level.editor_request_end_play()

def tick(delta):
    try:
        if state['phase'] == 'exit':
            if not level.is_in_play_in_editor(): exit_editor()
            return
        if time.monotonic() - state['started'] > 120:
            raise RuntimeError('PIE validation timed out at ' + state['phase'])
        worlds = unreal.EditorLevelLibrary.get_pie_worlds(False)
        if state['phase'] == 'wait':
            if len(worlds) < 3: return
            server = next((w for w in worlds if unreal.GameplayStatics.get_game_mode(w)), None)
            driver_world = next((w for w in worlds if w != server), None) if CLIENT_DRIVER else server
            ctrl = unreal.GameplayStatics.get_player_controller(driver_world, 0) if driver_world else None
            char = ctrl.get_controlled_pawn() if ctrl else None
            if not char or not char.get_equipped_revolver(): return
            player_state = char.get_editor_property('player_state')
            if not player_state: return
            pid = player_state.get_editor_property('player_id')
            observers = []
            for world in worlds:
                if world == driver_world: continue
                for other in unreal.GameplayStatics.get_all_actors_of_class(world, CHAR):
                    ps = other.get_editor_property('player_state')
                    if ps and ps.get_editor_property('player_id') == pid:
                        observers.append(setup(other))
            if len(observers) < 2: return
            authority = next(other for other in unreal.GameplayStatics.get_all_actors_of_class(server, CHAR)
                             if other.get_editor_property('player_state') and
                             other.get_editor_property('player_state').get_editor_property('player_id') == pid)
            input_subsystem = next(s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem)
                                   if s.get_world() == driver_world)
            state.update(ctrl=ctrl, input_subsystem=input_subsystem, authority=authority, owner=setup(char), observers=observers, worlds=len(worlds),
                         yaw=ctrl.get_control_rotation().yaw, phase='baseline', frame=0,
                         max_residual=0.0, montages=[False, False, False], clips=[{}, {}, {}],
                         foot_ranges=[[[1e9, -1e9] for _ in range(2)] for _ in range(3)], completed_tail=[False]*3)
            return
        state['frame'] += 1
        phase, frame = state['phase'], state['frame']
        if phase in ('ads_spin', 'settle'):
            state['input_subsystem'].inject_input_vector_for_action(AIM, unreal.Vector(1, 0, 0), [], [])
        bundles = [state['owner']] + state['observers']
        snaps = [sample(b) for b in bundles]
        for index, snap in enumerate(snaps):
            assert all(math.isfinite(x) for x in [snap['body'], snap['residual'], snap['head_yaw']] + snap['head_bone'])
            state['montages'][index] |= snap['montage_position'] is not None
            if snap['montage']:
                assert snap['playing'], 'Foot montage paused instead of playing'
                clip = state['clips'][index].setdefault(snap['montage'], dict(max_phase=0, samples=0))
                clip['max_phase'] = max(clip['max_phase'], snap['montage_position'] / snap['montage_length'])
                clip['samples'] += 1
                for foot, z in enumerate(snap['foot_z']):
                    state['foot_ranges'][index][foot][0] = min(state['foot_ranges'][index][foot][0], z)
                    state['foot_ranges'][index][foot][1] = max(state['foot_ranges'][index][foot][1], z)
                if not snap['active']: state['completed_tail'][index] = True
        state['max_residual'] = max(state['max_residual'], abs(snaps[0]['residual']))
        if frame % 15 == 0: state['samples'].append(dict(stage=phase, players=snaps))
        if phase == 'baseline' and frame >= 30:
            state['baseline_body'] = snaps[0]['body']
            state['yaw'] += 70
            state.update(phase='hold', frame=0)
        elif phase == 'hold' and frame >= 90:
            assert abs(norm(snaps[0]['body'] - state['baseline_body'])) < 0.1, 'Held glance rotated body'
            state.update(phase='spin', frame=0)
        elif phase in ('spin', 'reverse', 'ads_spin'):
            state['yaw'] += (-1 if phase == 'reverse' else 1) * 1080 * min(max(delta, 0.001), 0.05)
            if frame >= 100:
                if phase == 'spin': state.update(phase='reverse', frame=0)
                elif phase == 'reverse':
                    state.update(phase='ads_spin', frame=0)
                else: state.update(phase='settle', frame=0)
        elif phase == 'settle' and frame >= 100 and all(s['montage'] is None for s in snaps):
            assert state['max_residual'] < 101, 'Owner residual exceeded envelope'
            assert all(state['montages']), 'Foot montage missing on owner or observer'
            assert all(any(c['max_phase'] > 0.8 and c['samples'] >= 10 for c in clips.values()) for clips in state['clips']), 'No sustained late foot-step frames'
            assert all(any(hi - lo > 2 for lo, hi in feet) for feet in state['foot_ranges']), 'Foot bones did not animate'
            assert all(state['completed_tail']), 'Body settle truncated the foot step'
            assert all(not s['active'] for s in snaps), 'Turn failed to settle'
            assert all(s['aim_weight'] > 0.99 and s['ik_weight'] > 0.99 for s in snaps), 'ADS/arm IK missing on owner or observer'
            assert all(abs(norm(s['body'] - snaps[0]['body'])) < 0.5 for s in snaps[1:]), 'Observer body differs after settle'
            finish()
            return
        state['ctrl'].set_control_rotation(unreal.Rotator(pitch=15 if state['phase']=='ads_spin' else 0,
                                                        yaw=state['yaw'], roll=0))
    except Exception:
        finish(traceback.format_exc())

if not level.load_level('/Game/LUX/Maps/L_FPS_TestFacility'):
    finish('Map load failed')
else:
    handle = unreal.register_slate_pre_tick_callback(tick)
    level.editor_request_begin_play()
