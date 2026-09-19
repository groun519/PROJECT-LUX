# VB-01: fast-turn body policy

Status: turn checkpoint accepted for commit by the user on 2026-09-20; later tuning remains separate.

## Contract

- Body yaw is integrated from current view intent, independent of a turn clip's duration.
- A held 70-degree glance does not rotate the body by elapsed time alone.
- Continued input retargets an active turn every frame; opposite input releases the old target.
- Body/view separation is bounded at 100 degrees before normalized yaw is consumed by animation. This anatomical correction is allowed even after a single large flick.
- On release, the committed body target settles with about 20 degrees of remaining look. Camera input is never limited.
- Root-locked turn montages play forward in time at a tunable 1.5x rate, independently of body yaw. Same-direction body requests do not restart a playing foot step. Body settle lets the step finish; movement/death interrupts it, and an opposite active turn blends to the other direction.
- Removed paused montage seeking, replicated angular pose progress, and per-45-degree clip restarts. Continuing body turns request another foot step only after the current montage reaches natural blend-out.
- Look and hand smoothing history are transported into the current parent frame as the body/mesh rotates.
- Movement -> ViewBody -> skeletal mesh is an explicit tick dependency.
- Authority and owner use ControlRotation yaw; controller-less observers use replicated actor yaw. GetBaseAimRotation can read the server's delayed remote-camera cache and is not the body policy input.
- Removed the old clip-duration settings/replication and large-yaw-as-teleport reset; the fast-turn correction added no further component or animation assets.

## Automated evidence

- UE 5.8 Development Editor build: passed.
- `LUX.ViewBody.StationaryTurn`: passed. Actual component methods exercised at 30/60/144 FPS; signed 90/360/1080 degrees/sec spins, reverse, held glance, 170-degree flick, 180-degree reversal, settle, and movement cancellation.
- Three-player host-driven PIE: passed with two observers, including injected owner ADS/arm IK. Maximum owner residual was 77.439 degrees. Each viewpoint sustained a clip into its last 20%, animated foot height by more than 4 cm, and allowed the foot step to finish after body settle.
- Three-player client-driven PIE: passed the same strengthened checks on owner, authority and second client. Maximum owner residual was 76.335 degrees; all three played late frames, moved foot bones, and completed their remaining foot step after body settle. All aim/arm-IK weights reached 1.0 and settled body yaw matched within 0.5 degrees.
- Logs: `Saved/Logs/VB_FastTurn_Automation.log`, `Saved/Logs/VB_FastTurn_PIE.log`, `Saved/Logs/VB_FastTurn_ClientPIE.log`.
- PIE driver: `Scripts/Validation/validate_fast_turn_runtime.py` (does not save assets). Run with `-ExecutePythonScript` in a disposable Editor configured for three-player listen-server PIE; add `-TurnDriverClient` for client-driven input. Results go to `Saved/Codex/validate_fast_turn_{host,client}.json`.

## Scope and follow-up

- This checkpoint includes the accumulated View/Body policy, locomotion/root offset and integrated upper-body/weapon IK needed by the current AnimBP. It preserves the already-tested mannequin/mesh-query setup; it does not declare the entire weapon-obstruction workstream complete.
- Local editor preferences and diagnostic assets are excluded from the commit. External turn clips stay local under the ignored GaspFix directory.

- The automated PIE run uses NullRHI; it checks runtime state/pose availability, not subjective foot planting, gaze or muzzle quality.
- The user accepted the current turn behavior for this checkpoint. Continue visual tuning of fast reversals, multiple full spins, ADS at close range and foot planting separately.
- Serialized view yaw cannot recover the intended sign of more than 180 degrees between two samples. Handling that case requires input/turn-intent transport, beyond this checkpoint's network contract.
- Latency/loss and final foot planting polish remain unverified; checkpoint acceptance does not mean final animation polish.
- The foot-step clock deliberately does not constrain body speed. At extreme spin rates, exact planted-foot/world rotation matching still requires later asset/turn-curve tuning; do not reintroduce per-frame seeking as a shortcut.
