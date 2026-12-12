# PROJECT LUX - Asset Plan

> 문서 상태: Pre-Production / Candidate Registry  
> 목적: 보유 Fab 라이브러리와 신규 후보를 PROJECT LUX의 개발 Phase에 연결하고, 실제 채택 전 검증 항목을 고정한다.  
> 원칙: 에셋은 이름만 보고 채택하지 않는다. 필요한 Phase에서 직접 프로젝트에 넣어 기술/시각/라이선스/성능을 검증한 뒤 채택한다.

---

# 0. 사용 원칙

## 0.1 임시 에셋 교체 방식 지양

PROJECT LUX는 가능한 한 처음부터 실제 출시 빌드에 계속 사용할 수 있는 에셋을 선택한다.

단, 다음은 허용한다.

- 같은 최종 에셋 팩의 일부만 먼저 사용
- 실제 기능 검증용 Test Map
- 개발 전용 Debug Actor / Console Command
- Phase에서 후보를 검증한 뒤 부적합하면 해당 Phase 안에서 교체

## 0.2 Blueprint 정책

Blueprint 사용 여부만으로 에셋을 탈락시키지 않는다.

채택 판단 순서:

1. PROJECT LUX와의 적합성
2. 직접 구현 대비 절약되는 시간
3. 멀티플레이/서버 권한 구조와의 충돌 여부
4. C++ 프로젝트에 격리 또는 확장 가능한지
5. Blueprint 의존도
6. UE 5.8 호환성
7. 라이선스
8. 유지보수 비용

게임의 핵심 권한 구조는 외부 Blueprint Framework에 맡기지 않는다.

## 0.3 라이선스

- 공개 Fab 페이지에서 현재 라이선스 유형을 확인한다.
- 과거 UE Marketplace 취득 에셋의 실제 보유 라이선스가 중요한 경우 사용자에게 확인한다.
- 상용 출시 가능한 권리가 확인되지 않은 에셋은 채택 완료로 표시하지 않는다.
- CC 계열 에셋은 표시 의무를 별도 기록한다.

---

# 1. Phase 00~01 우선 Asset Set

현재 첫 번째 목표는 **멀티플레이 리볼버 FPS 기반**이다.

## 1.1 환경 - Big Star Station

보유 에셋.

Fab:
https://www.fab.com/listings/9cff72cf-bd72-4f4b-bab0-ec556a25e37d

현재 조사:

- 142 Unique Meshes
- Modular walls / floors / ceilings
- Corridors
- Large rooms
- Terminal panels
- Light fixtures
- Cables
- Caution decals
- Lumen setup
- 폐쇄 SF 시설 컨셉과 현재 보유 환경 중 가장 높은 적합성

Phase 00 검증:

- UE 5.8에서 정상 로드
- Character scale과 문/복도 폭 확인
- Collision 품질
- 5~6인 플레이 시 시야/동선 문제
- Lumen 사용 시 기본 성능
- 가까운 1인칭 시점에서 텍스처/메시 품질
- 조명 Mesh를 향후 파괴 가능한 Actor로 분리하기 쉬운지

Phase 00 결과:

- Big Star 모듈 43개로 `/Game/LUX/Maps/L_FPS_TestFacility` 구성 및 UE 5.8 로드 성공
- PlayerStart 6개 최소 260 cm 간격, 핵심 Floor / Wall / Corridor Mesh Collision 확인
- 6 Player PIE에서 원격 Character 5개 표시와 시설 동선 / 그림자 / Lumen 표현 확인
- 6개 렌더링 World 단일 Editor Process Smoke 측정 평균 16.95 ms, P95 19.44 ms
- 대표 시야 과노출을 해결하기 위해 프로젝트 소유 Test Facility의 Point Light Intensity와 Map 전용 Exposure Compensation만 조정
- 원본 Big Star Station 에셋은 이동하거나 수정하지 않음

채택 기준:

- 위 조건에 치명적 문제가 없으면 시설 기본 Kit 1순위로 유지
- 전체 Demo Map을 그대로 쓰지 않고, 실제 게임에 사용할 모듈로 Test Facility를 구성

현재 상태: **Adopt for Prototype / Phase 00 Validated**

---

## 1.2 시민 캐릭터 - Stylized Character Kit: Casual 01

보유 에셋.

Legacy Marketplace:
https://www.unrealengine.com/marketplace/en-US/product/stylized-male-character-kit-casual

현재 조사:

- RocketArts 제작
- Modular stylized male character
- Head / Head Accessory / Torso / Arms / Legs
- 3 pre-constructed characters
- Epic Skeleton Rig
- 23k~31k vertex 수준
- 원래 지원 표기는 UE 5.4까지
- 일반 실험 참가자 설정에는 군인 캐릭터보다 적합
- Epic 공식 Modular Character 문서에서도 예시용 자산으로 사용된 이력이 있음

주의:

- Fab로 정상 마이그레이션되지 않은 Legacy 자산
- UE 5.8 공식 지원 표기가 없음
- IK bones 없음
- 남성 중심 구성
- 최종 게임에 필요한 성별/외형 다양성은 부족할 수 있음

Phase 00 검증:

- UE 5.8 Migration
- Skeleton / IK Retarget
- Animation Starter Pack과의 호환
- 5~6개 외형 Variation 확보 가능 여부
- 1인칭 카메라에서 자기 몸 일부를 사용할지 여부와 호환
- 타 플레이어 3인칭 표시 품질

Phase 00 결과:

- UE 5.8에서 `MESH_PC_00` 로드 및 Animation Starter Pack Retarget Skeleton 연결 성공
- 2인 및 6인 PIE에서 OwnerNoSee와 Remote Third-Person 표시, 복제 이동, Locomotion 확인
- Premade Character 4개와 Modular Part 구성을 확인해 5~6인 외형 후보 조합 가능
- Phase 00 Runtime은 네트워크 기반 검증을 위해 `MESH_PC_00` 하나만 사용하며 외형 선택 / 동기화는 후속 범위로 유지

채택 기준:

- 기술적으로 안정적이고 아트 방향에 맞으면 시민 기본 Character Kit로 사용
- 시각 방향 또는 다양성 문제가 크면 Phase 00 안에서 대체 후보를 확정한 뒤 완료

현재 상태: **Adopt for Prototype / Phase 00 Validated**

---

## 1.3 기본 로코모션 - Animation Starter Pack

보유 에셋 / Epic 무료.

Fab:
https://www.fab.com/listings/98ff449d-79db-4f54-9303-75486c4fb9d9

현재 조사:

- Epic Games
- 62 animations
- Classic Mannequin 기준
- Legacy 태그가 있으나 UE 5.8 공식 문서에서도 Layered Animation / Retarget 예제로 계속 사용
- PROJECT LUX에서는 외부 Framework가 아니라 Animation source로만 사용

사용 목적:

- 기본 Idle / Walk / Run / Jump
- Phase 01 Third-Person Revolver upper-body animation과 lower-body locomotion blend의 기반
- 필요 애니메이션은 UE5 IK Retargeter로 프로젝트 캐릭터에 맞춤

Phase 00 결과:

- Idle / Forward / Backward / Left / Right 5종을 Casual 01 Skeleton으로 Retarget
- 6 Sample 2D BlendSpace와 최소 AnimBP로 Speed / Direction Locomotion 구성
- 2인 및 6인 PIE에서 Remote Character 이동과 Animation 갱신 확인

현재 상태: **Use / Phase 00 Validated / Phase 01 Foundation**

---

## 1.4 1인칭 리볼버 애니메이션 - Revolver one hand animations | First Person Gameplay

보유 에셋.

Fab:
https://www.fab.com/listings/b638db29-63a3-4eca-80eb-1fc8d932f0b9

현재 사용 방향:

- Phase 01의 FP 리볼버 팔 애니메이션 1순위
- Aim / Fire / Single Bullet Reload / Walk / AimWalk / Sprint 사용
- Character / Revolver Control Rig 검증
- 포함 Revolver Mesh 2개를 최종 총기 후보로 먼저 확인
- R21 상체 애니메이션을 TP에도 재사용 가능한지 검증
- TP 하체는 별도 Locomotion과 Layered Blend Per Bone으로 결합
- Head / Neck은 Camera 방향 기반 Look / IK로 별도 처리

Phase 01 검증:

- UE 5.8 Import
- FP skeleton
- Single Bullet Reload
- Aim / Fire
- Control Rig
- 포함 Revolver Mesh 품질
- TP upper-body retarget 품질
- 포함 총기 SFX 실제 존재 여부
- Fire / Dry Fire / Hammer·Trigger / Cylinder Open·Close / Round Insert / Handling 커버 여부
- Local owner FP visibility
- Remote player FP arms 비노출

채택 기준:

- UE 5.8에서 문제가 없으면 기본 FP 리볼버 애니메이션 세트로 채택
- TP 상체 재사용이 자연스러우면 별도 TP 리볼버 애니메이션은 구매하지 않음
- 포함 Revolver Mesh가 부적합하면 애니메이션은 유지하고 Mesh만 교체
- 트레일러에서 확인된 총기 사운드가 실제 배포 Content에 포함되어 있고 품질이 충분하면 Phase 01 기본 Revolver SFX로 채택
- 사운드가 일부 부족한 경우 별도 SFX 팩 전체를 사기보다 부족한 항목만 보강

현재 상태: **Adopt / Phase 01-A Validated**

런타임 에셋 연결:

- `BP_LuxGameMode`가 `BP_LuxCharacter`를 플레이어로 지정한다.
- `BP_LuxCharacter`에서 캐릭터 메시, 팔, AnimBP, 입력과 기본 리볼버 클래스를 지정한다.
- `BP_LuxRevolver`에서 총기 메시, AnimBP, 발사·재장전 애니메이션과 VFX/SFX를 지정한다.
- `ABP_LuxCharacter`에서 점프 및 제자리 회전 애니메이션을 지정한다.

오디오 방향:

- 트레일러에서 리볼버 사운드가 확인되었으므로 우선 R21 내부 SFX 사용을 전제로 한다.
- 실제 SoundWave / SoundCue / MetaSound 포함 여부는 01-A에서 확인한다.
- 확인 전에는 별도 리볼버 SFX 에셋을 구매하지 않는다.

### 1.4-A 3인칭 제자리 회전 - Pistol and Rifle Locomotion Animations 1700

보유 Fab 라이브러리 에셋 / FBX 배포본.

Fab:
https://www.fab.com/listings/509f8c0a-3eb8-46cb-bda9-3cf1a48d6aa0

로컬 구성:

- Vault 식별 경로: `Pistol_and_Rifle_Locomotion_Animations_1700-509f8c0a`
- 원본 Content 경로: `/Game/GaspFix/Animations/Pistol/TurnInPlace`
- 원본 Skeleton: `/Game/GaspFix/Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin_Skeleton`
- Casual 01 Retarget 결과: `/Game/LUX/Animation/Retarget/TurnInPlace`
- 사용 범위: 권총 Stand Turn 45 / 90 / 135 / 180도, 좌우 각 1개

적용 결과:

- 현재 런타임 `SK_Mannequin` Skeleton으로 8개 Turn clip Retarget 성공
- 실제 몸 방향은 `ULuxViewBodyRotationComponent`가 소유하고, Turn clip은 Force Root Lock으로 발 디딤만 제공
- 하체 `TurnInPlaceGroup.TurnInPlaceSlot`과 상체 Fire / Reload `DefaultSlot`을 분리해 동시 재생 경로 충돌 방지
- 정지 상태에서 시선-몸 차이 60도 이후 같은 방향 입력 12도를 확인해 Turn을 시작하며, 잔여각 100도 초과 시 해부학적 보정으로 회전 시작
- 45도 단위로 선택한 clip은 기본 1.5배속으로 재생하고, 같은 방향 요청에는 재시작하지 않음. 몸 회전 완료 후 발 디딤은 마무리하며 이동/사망 시 Blend Out
- 원본과 IK Rig는 `/Content/GaspFix/` 아래 로컬 전용으로 유지하고, 프로젝트에서 사용하는 Retarget 결과는 `Content/LUX`에 보관
- Fab 페이지는 UEFN Mannequin 기반과 기본 IK Retarget 필요성을 명시한다. 실제 취득 라이선스는 사용자 Fab 라이브러리 기록을 기준으로 하며 저장소에는 원본을 재배포하지 않는다.

현재 상태: **Local Prototype Use / Turn-In-Place Validated**

### 1.4-B 3인칭 점프 - Pistol and Rifle Locomotion Animations 1700

- 동일 Fab FBX 배포본의 권총 Jump 5종(Start L/R, Fall Loop, Land L/R)을 사용한다.
- 원본: `/Game/GaspFix/Animations/Pistol/Jump` (UEFN Mannequin Skeleton).
- Casual 01 Retarget: `/Game/LUX/Animation/Retarget/Jump` (`SK_Mannequin` Skeleton).
- `Force Root Lock`을 적용하고 캐릭터 이동은 `CharacterMovement`가 담당한다.
- `/Content/GaspFix/`는 `.gitignore`로 제외된 로컬 전용 경로다.
- UE 5.8 빌드와 3인 PIE 동작 검증 완료. 시각적 품질 확인은 남아 있다.

### 1.4-C 3인칭 앉기 - Animation Starter Pack / FPS Template

- Phase 00에서 미확정으로 제외했던 Crouch를 사용자 요청으로 별도 후속 범위에서 채택했다.
- 원본: `/Game/AnimStarterPack`의 Rifle Hip Crouch Idle 및 전·후·좌·우 Walk 5종.
- 기존 `RTG_AnimStarterPack_To_Casual01`로 `/Game/LUX/Animation/Retarget/A_Lux_Crouch_*`에 Retarget했다.
- `/Game/LUX/Animation/Locomotion/BS_Lux_Crouch`에서 방향·속도 기반 하체 포즈를 만들고 기존 리볼버 상체 레이어를 유지한다.
- Ctrl 홀드 입력과 캡슐·이동속도·네트워크 상태는 Unreal `ACharacter::Crouch` / `CharacterMovement`가 담당한다.
- 앉기는 지상에서만 적용한다. 공중에서 Ctrl을 누른 채 착지하면 앉고, 착지 전에 놓으면 서 있는 상태를 유지한다.
- 앉은 상태에는 서서 도는 Turn-in-Place 발 애니메이션을 재생하지 않는다. 전용 앉은 회전 애니메이션은 현재 범위에 포함하지 않는다.
- UE 5.8 빌드, AnimBP 컴파일, 3인 PIE의 클라이언트 앉기·이동·일어서기 상태 복제를 확인했다. 실제 Ctrl 키와 자세의 시각적 체감은 사용자 검수 대기다.
- 첫 제작 시 `BS_Lux_Crouch`의 샘플 배치는 저장됐지만 런타임 재샘플링 데이터가 저장되지 않아 앉기 상태에서도 서 있는 포즈가 재생됐다. BlendSpace Editor에서 재샘플링한 뒤 에셋을 dirty 처리해 다시 저장했다.
- 수정 후 3인 PIE에서 앉기 포즈와 복귀를 본 위치로 검증했다. 세 관점 모두 머리 높이가 약 169→111 cm로 낮아지고 발 높이는 약 21→24 cm로 유지되며, 일어서면 원래 높이로 복귀한다. 실제 Ctrl 키 입력과 이동 중 시각적 체감은 사용자 검수 대기다.
- 후속 실험: 보유 FPS Template의 `MM_Pistol_Crouch_Idle`을 FBX로 추출하여 `/Game/External/FPSTemplate`에 로컬 전용으로 가져오고, 기존 Gasp IK Retargeter로 Casual 01에 리타겟했다. `BS_Lux_Crouch`의 Idle 샘플만 해당 결과로 바꾸었으며 이동 샘플과 리볼버 상체 레이어는 유지한다.
- 리타겟된 Idle은 `/Game/LUX/Animation/Retarget/A_Lux_Crouch_Idle_FPSTemplate`에 보관하며 BlendSpace에서 직접 참조한다. 원본은 `/Content/External/FPSTemplate/`에서 Git 제외한다. 기존 Casual 01 메시와 Skeleton은 여전히 로컬 외부 에셋으로 필요하다.
- 실험 검증: UE 5.8 Development Editor 빌드와 에셋 재로드를 확인했다. 3인 PIE에서 호스트에 자동 앉기 요청을 유지하고 테스트 중 숨겨진 메시의 포즈 평가를 강제했을 때, 세 월드에서 앉기 상태와 새 Idle 골반 높이(약 40.3cm)를 확인했다. 실제 Ctrl 입력, 움직임 전환과 화면상 품질은 확인하지 않았다.

---

## 1.5 총격 VFX - Muzzle Flash

VLCG Revolver Animations는 Fire particle을 포함하지 않는다.

1차 후보:
https://www.fab.com/listings/435b3bcb-d7f5-467d-99aa-2edc97a6c5fd

Muzzle Flash (Niagara System)

현재 조사:

- Unreal Engine용
- Niagara
- 무료
- 학습용 무료 자산으로 배포
- 총구 화염 단일 목적이라 의존성이 작음

Phase 01 검증:

- 리볼버 크기와 비율
- 어두운 시설에서 순간 조명 느낌
- Multiplayer multicast 시 성능
- Live / Blank / Rubber에 동일한 발사 위협 연출로 사용할 수 있는지

채택 기준:

- 비주얼 품질이 충분하면 최종 사용
- 부족하면 Phase 01 안에서 Niagara 기반 유료 후보로 교체

현재 상태: **Primary Free Candidate / Phase 01 Validation**

---

## 1.6 피격 / 혈흔 / 환경 VFX - Realistic Starter VFX Pack Vol 2

보유 에셋.

Fab:
https://www.fab.com/listings/ac2818b3-7d35-4cf5-a1af-cbf8ff5c61c1

현재 조사:

- 56 unique effects
- Blood
- Hit
- Sparks
- Smoke
- Steam
- Fire
- Destruction
- Explosion 등
- MuzzleFlash는 이 Vol 2 설명에는 명시되지 않음
- 제작사의 별도 Niagara Pack이 존재하므로 이 팩의 내부 파티클 방식은 실제 프로젝트에서 확인 필요

Phase 01 사용 목적:

- 실탄 피격 Blood 후보
- 벽/금속 Impact 후보
- 향후 환경 Steam / Spark 재활용 가능성 확인

현재 적용:

- UE 5.9 실탄 피격 효과로 `/Game/LUX/VFX/P_Lux_BloodHit_Directed` 변형을 사용한다. Skeleton 의존성은 없다.
- 원본 팩은 `/Game/Realistic_Starter_VFX_Pack_Vol2/`에 로컬로 설치하며 Git에서 제외한다. 변형 에셋은 원본 팩의 리소스를 참조한다.

채택 기준:

- UE 5.8에서 문제 없고 기술 방식이 유지 가능한 경우 필요한 Effect만 사용
- Muzzle Flash 자산으로는 기대하지 않음

현재 상태: **Owned Candidate / Phase 01 Validation**

---

## 1.7 탄환 궤적 VFX - Niagara Examples Pack

- Epic Games 무료 Fab 에셋: https://www.fab.com/listings/0e188eca-4e54-4fb2-a9ed-d8b8a565e600
- 로컬 원본: `/Game/NiagaraExamples/`, Git 제외. 확인한 `NS_BulletTracer` 저장 버전은 UE 5.7.2이며, 캐릭터 Skeleton 의존성은 없다.
- 용도: Phase 01 총알 궤적. 프로젝트 소유 `/Game/LUX/VFX/NS_Lux_BulletTrail` 변형은 원본 팩의 머티리얼을 사용한다.
- 가스통 폭발에는 원본 `/Game/NiagaraExamples/FX_Explosions/NS_Explosion_Medium`을 사용한다. Skeleton 의존성은 없다.
- UE 5.9에서 로드와 Niagara 컴파일을 확인했고, 3인 PIE에서 발사별 생성과 정리를 확인했다. 화면 품질은 플레이 테스트에서 조정한다.

---

# 2. FPS 시스템에 사용하지 않는 기존 후보

## FPS Automatic Rifle 01 Animations

보유 에셋이지만 PROJECT LUX는 리볼버 단일 총기 방향으로 변경되었으므로 Phase 01에서 사용하지 않는다.

상태: **Not Used for PROJECT LUX FPS**

## Low Poly Shooter Pack - Free Sample

구형 UE 4.26~4.27 기반 Shooter Framework이므로 PROJECT LUX 코드 기반으로 사용하지 않는다.

필요한 독립 Mesh/Content가 특별히 발견되는 경우만 별도 검토.

상태: **Rejected as Framework**

## Ultimate Character

보유 에셋이지만 전체 Blueprint Character Framework이므로 현재 Player 기반으로 사용하지 않는다.

상태: **Not Used as Core Character Framework**

---

## 발소리 프로토타입 - Concrete Walking

- 사용자 제공 원본: `freeeverythingxx-walking-on-concrete-ver-2-268513.mp3`.
- UE 5.9에서 발소리 4개를 분리해 `/Game/External/FootstepConcrete/`에 SoundWave와 SoundCue로 임포트한다. Skeleton 의존성은 없다.
- 걷기와 달리기의 발 디딤 및 점프 착지에 사용하는 로컬 프로토타입이다. 이동 블렌드의 이벤트 누락을 막고 SoundCue에서 캐릭터별 짧은 중복 재생을 제한한다. 원본 출처와 배포 조건을 확인하기 전까지 해당 Content 경로는 Git에서 제외한다.
- 재생 볼륨 배율은 앉기 0.5, 걷기 0.75, 달리기 1.0, 착지 1.25다. 원격 플레이어의 달리기는 실제 이동 속도로 구분한다.

---

# 3. 후속 Phase Asset Candidate Registry

아래 후보는 지금 프로젝트에 전부 추가하지 않는다. 해당 Phase에 도달했을 때 검증한다.

## 로비와 데스매치 환경 에셋

- **Big Star Station**의 `/Game/BigStarStation/`은 벽, 바닥, 천장, 계단과 시설 장비에 사용한다.
- **Military Training Facility**의 `/Game/MilitaryFiringRange/`는 로비 구조, 기둥, 난간, 셔터와 배관에 사용한다.
- **Safe House**의 `/Game/Safe_House/`는 접수대 주변과 온실, 정비실, 보관실의 가구 및 설비에 사용한다.
- 세 팩 모두 환경용 Static Mesh로 Skeleton이 필요 없다. 원본은 Git에서 제외한다. 다른 워크트리에서도 세 경로를 그대로 갖춰야 한다.
- UE 5.9에서 `L_Lobby`와 `L_CombatTest`, `L_CombatTest_Medium`, `L_CombatTest_Large`를 로드하고 렌더링 및 PIE 이동을 확인했다. 별도 PC 성능 검증은 남아 있다.

| 에셋 | 예상 Phase | 목적 | 현재 판단 |
|---|---:|---|---|
| LXR - Light Detection | 07 | 실제 3D 광량 측정 | 핵심 후보 |
| Customizable Interaction Plugin | 12 | 공통 Interaction | 핵심 후보 |
| Replicated Grab System | 13~14 | 샘플/전력셀 물리 운반 | 핵심 후보 |
| Realistic Lab. Laboratory Equipment | Map/Task | 실험실 Props | 최종 사용 유력 |
| Modular Sci-Fi Indoor/Outdoor | Map | 시설 보조 Kit | 보조 후보 |
| Mission to Minerva | Map | 발전/산업 설비 Props | 보조 후보 |
| OLD OFFICE Interior | Map | 관리/기록/폐쇄 구역 | 선택 후보 |
| Surface Forge | 20 | 환경 Material Polish | 후반 후보 |
| Military Training Facility | 필요 시 | 산업/훈련 구역 Props | 보조 후보 |
| Mechanic Character Sarah | Character 재검토 | 인간 캐릭터 대체/추가 | 후보 |
| Sci-Fi Troopers Collection | Character fallback | 네트워크 Character 대역 | 낮은 우선도 |
| Elite Soldiers | Character fallback | 네트워크 Character 대역 | 낮은 우선도 |
| Primitive Characters | - | 컨셉 불일치 | 제외 |
| Hands for VR SciFi | - | Revolver kit와 중복 가능 | 보류 |
| Interaction System | - | Customizable Interaction Plugin보다 우선도 낮음 | 보류 |
| Inventory System | - | 현재 필요 범위보다 큼 | 제외 |
| Ninja Input | - | Native Enhanced Input으로 충분 | 제외 |
| Dunpix Weapon Customization | - | 단일 리볼버 게임에 과도함 | 제외 |

---

# 4. Phase별 Asset 검증 기록 방식

각 Phase 문서의 Asset Validation 결과에 다음을 기록한다.

- Asset name
- Source
- Owned / Free / Purchase
- License
- UE Version
- Import result
- Dependencies
- Blueprint/C++ dependency
- Network dependency
- Visual fit
- Performance issue
- Adopt / Partial Adopt / Reject
- Reason

에셋이 Reject되면 그 이유와 대체 후보를 남겨 같은 조사를 반복하지 않는다.

---

# 5. 현재 결론

Phase 00~01에서 우선 검증할 조합:

1. Big Star Station - 시설 Kit
2. Stylized Character Kit: Casual 01 - 시민 Character 후보
3. Animation Starter Pack - lower-body locomotion
4. Revolver one hand animations | First Person Gameplay - 보유 / FP 리볼버 애니메이션
5. Muzzle Flash (Niagara System) - 총구 VFX
6. Realistic Starter VFX Pack Vol 2 - 피격/혈흔 후보

이 조합이 통과하면 첫 번째 FPS Milestone에서 별도의 임시 총/캐릭터/맵으로 교체하는 과정 없이 후속 Phase로 이어간다.

# UI fonts

- **Pretendard** (upstream commit `7aeb0698819be2b4097dae8ec8fe6a795e5cf3ae`): Regular, SemiBold, Bold and ExtraBold for the main menu and settings. License: SIL Open Font License 1.1; see `Docs/ThirdParty/Pretendard-LICENSE.txt`.
- Source fonts are local under `SourceArt/Fonts/Pretendard/`; project font assets under `/Game/LUX/UI/Fonts/` embed the font data for distribution. Skeleton: not applicable.
