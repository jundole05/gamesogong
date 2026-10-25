# 코딩 워크 인계 — StarterVegetation_v001

게임용 파일은 Resources/Environment/Nature/StarterVegetation_v001/Exports 아래에 있다.

- veg_tree_broadleaf_medium_v001.glb: 중형 활엽수 하나, 지면 원점 0, 약 5.6m.
- veg_grass_clump_v001.glb: 풀 군집 하나, 지면 원점 0, 최대 약 0.383m.
- vegetation_instances_v001.glb: 같은 나무 3개·풀 36개의 배치 예시. 식생만 포함하고 원점 배치 높이는 기존 집 외부 지면 -0.25m다.

재질은 OPAQUE다. 식생 잎/풀의 doubleSided=true, 껍질은 false다. 얇은 실제 잎 메시이므로 알파 카드로 취급해 별도 cutoff나 BLEND를 강제로 적용하지 않는다. 모든 재질의 metallicFactor=0을 유지한다. 아틀라스의 Normal/MR 색 공간과 노멀 +Y를 유지한다. 바람·골격·충돌·LOD가 구현돼 있다고 가정하지 않는다.

요청 예시:

> StarterVegetation_v001/README.md와 PLACEMENT_SPEC.md를 참고해 기존 3D 시험에 나무·풀 GLB를 추가해줘. 기존 CottageKit 4×4 집과 성인을 함께 배치하고 m 단위/축 변환을 중복 적용하지 마. 독립 식생 원점은 지면 0이고 제공 배치 예시는 외부 지면 -0.25m라는 차이를 반영해줘. OPAQUE/양면 설정과 노멀맵을 유지하고 가까운/먼 시점 및 여러 방향에서 잎 뒷면·수관 밀도·풀 바닥 접점·반복감을 확인할 수 있게 해줘. 반복 메시/재질/이미지를 가능한 재사용하고 성능은 실제 측정값만 보고해줘. 바람·물리·충돌 기능은 이 리소스에 포함돼 있다고 처리하지 마. 기존 원본과 이전 GLB는 수정하지 마.

나무 GLB 6,938정점/5,932삼각형, 풀 GLB 168정점/120삼각형이다. 배치 GLB는 고유 메시 2개·재질 2개·이미지 6개이며 배치 합계 26,862정점/22,116삼각형이다. 이 숫자는 FPS·draw call 또는 실제 GPU 호출 수 측정치가 아니다. 집/성인과 검수 무대는 식생 GLB에 포함하지 않는다.

이번 모델링 채팅에서는 게임 코드 수정·빌드·실행·성능 시험을 하지 않았다. 기존 캐릭터 의복/접지와 주택의 기존 QC는 새 식생 문제와 구분한다.
