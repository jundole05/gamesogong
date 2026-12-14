# 플레이어 인벤토리·HUD 그림 v001

2026-10-31, CODE-023. 내장 `image_gen` 이미지 편집 도구로 제작하고 생성된 PNG를 그대로 복사했다. CLI/API 대체 도구나 별도 배경 제거·보정은 사용하지 않았다.

## 파일과 참고

- `player_portrait_full_v001.png`: **1070×1470 RGBA**, 투명 배경 전신. 인벤토리 액자에 비율을 유지해 표시한다.
- `player_portrait_head_v001.png`: **1254×1254 RGBA**, 투명 배경 얼굴·어깨. 전신 결과를 참고해 같은 얼굴로 만든 정사각 초상화다. 도구가 반환한 원본 해상도를 보존했으므로 요청서의 예시 256px보다 크다. HUD에서는 원래 초상화 반지름 37 논리 px로 표시한다.
- `Reference/player_concept_codex.png`: 얼굴, 눈·눈썹, 피부색, 갈색의 뾰족한 머리, 표정, 부드러운 저다각형 채색과 조명의 기준.
- `Reference/player_3d_outfit_lodw_v010.png`: **의상만** 참고. 이 그림의 모자·얼굴·머리는 적용하지 않는다.

얼굴·머리의 동일 인상을 우선해 정면에 가깝게 세웠다. 녹색 망토·어깨 갑옷을 제거하고 소매를 걷은 모래색 작업 상의, 갈색 바지·낮은 신발, 허리 검을 적용했다. 가죽 주머니와 팔 보호대는 남겼다. 정면화한 얼굴이 원본과 같은 사람으로 느껴지는지는 사용자 검수가 필요하다. 참고 그림 원본과 3D 모델은 변경하지 않았다.

## 방어구를 입은 초상화 (`Armor/`)

`portrait_<방어구 키>.png`(440×740, 가방 화면)와 `head_<방어구 키>.png`(256×256, 상태 표시). 얼굴과 머리는
`player_portrait_head_v001.png`를 그대로 쓰고, 그 둘레에 게임의 갑옷 모델을 렌더링했다.
`tools/blender/make_equipment.py -- portraits`로 만든다.

## 실제 사용한 프롬프트

### 전신 — 입력 순서: 원래 예상 그림 / 게임 의상 참고

```text
Use case: identity-preserve. Asset: transparent full-body RPG inventory illustration, portrait canvas approximately 1024x1408, width:height near 170:230. Edit target/reference 1 is the original brown spiky-haired young male adventurer concept. Identity is paramount: preserve this exact person's youthful facial features, kind subtle expression, brown eyes and eyebrows, warm skin, and the same faceted tousled brown hairstyle and color. Do NOT borrow the face, black hair or cap of reference 2. Reference 2 is clothing reference ONLY. Turn the body to face directly forward in a relaxed upright neutral stance, arms naturally relaxed with small gap from torso. Face nearly front-facing; prioritize preserving the same face over exact head rotation. Replace the elaborate green cloak, green armor, shoulder plates and tall boots with the CURRENT GAME outfit: simple sand/tan ochre work shirt, sleeves rolled up to below elbows, brown trousers, brown low leather shoes, brown belt and a sheathed sword at the hip. A small brown leather waist pouch and subtle forearm leather guards may remain if fitting; no cloak, no shoulder armor, no hat. Follow reference 1's softly shaded low-poly/faceted fantasy art style, proportions, gentle warm directional lighting. One character only, centered, visible from hair tips to shoe soles, full hands visible, modest 5 percent clear margins above hair and below feet, shoulders and sword not cropped. Entire background genuinely transparent RGBA, no ground plane or ground shadow, no white/gray/checkered backdrop, no text or watermark.
```

### 얼굴 — 입력: 위 전신 결과

```text
Use case: identity-preserve / background-extraction. Make a 256x256-pixel square transparent RGBA head-and-shoulders HUD portrait, using ONLY this supplied full-body character image. Crop/reframe the existing image to include all the spiky brown hair, exact face, neck and upper shoulders down to upper chest. DO NOT redesign or change the face, hair, eyes, expression, shirt, lighting, or low-poly soft painted style; this must look like a close crop of the same already-finished illustration, same nearly frontal view. Center head, modest transparent space above and beside hair, shoulders extend naturally to lower edges. No additional body/objects, no circle frame, no text, no watermark, no background or ground shadow. True transparency, not white/black/checkerboard. Requested output dimensions exactly 256x256.
```

## 게임 연결과 검수

- `TutorialRenderer::ImageFit`은 실제 PNG 크기에서 비율을 계산하여 액자 안쪽 12px 및 아래 레벨 문구 공간 안에 맞춘다.
- `ImageCircle`의 원형 삼각형 마스크로 HUD를 그린다. 사각 모서리가 원형 장식 밖으로 나오지 않는다.
- 전신·얼굴 각각 로딩 실패 시 종전 2D 캐릭터·캐릭터 시트 초상화로 독립적으로 대체한다. 실패도 세션 캐시하므로 파일을 복구한 뒤 게임을 재시작한다.
- CODE-022의 `Resources/UI/` 재귀 복사에 두 그림이 자동 포함된다.
- RGBA 알파 범위 0~255, 투명 모서리, 전신의 머리·발끝 여백을 자산 검사했다. 게임 빌드·실행·최종 UI 검수는 수행하지 않았다.
