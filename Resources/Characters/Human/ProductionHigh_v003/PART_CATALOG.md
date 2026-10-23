# 성인 고밀도 공용 원본 목록

Blender 실제 편집 메시 기준. 모든 새 원본이 300,000~500,000정점 범위다. 각 파일은 로컬 메시·재질과 정적 참고 골격을 포함한다. 조립과 동작은 `Examples/`에서 확인한다.

| 부위·슬롯 | 정점 | 삼각형 | 원본 |
|---|---:|---:|---|
| 머리·얼굴 `head` | 377,848 | 754,954 | [Blender](Parts/hum_adult_head_production_v003.blend) |
| 헤어 `hair` | 416,858 | 832,672 | [Blender](Parts/hum_adult_hair_production_v003.blend) |
| 몸통 `torso` | 438,125 | 876,144 | [Blender](Parts/hum_adult_torso_production_v003.blend) |
| 왼팔 `arm.L` | 350,000 | 699,968 | [Blender](Parts/hum_adult_arm_L_production_v003.blend) |
| 오른팔 `arm.R` | 350,000 | 699,968 | [Blender](Parts/hum_adult_arm_R_production_v003.blend) |
| 왼손 `hand.L` | 314,801 | 629,034 | [Blender](Parts/hum_adult_hand_L_production_v003.blend) |
| 오른손 `hand.R` | 314,801 | 629,034 | [Blender](Parts/hum_adult_hand_R_production_v003.blend) |
| 왼다리 `leg.L` | 314,160 | 628,272 | [Blender](Parts/hum_adult_leg_L_production_v003.blend) |
| 오른다리 `leg.R` | 314,160 | 628,272 | [Blender](Parts/hum_adult_leg_R_production_v003.blend) |
| 왼발 `foot.L` | 350,000 | 699,974 | [Blender](Parts/hum_adult_foot_L_production_v003.blend) |
| 오른발 `foot.R` | 350,000 | 699,974 | [Blender](Parts/hum_adult_foot_R_production_v003.blend) |
| 상의 `top` | 350,000 | 699,992 | [Blender](Parts/hum_adult_top_production_v003.blend) |
| 하의 `bottom` | 350,000 | 699,996 | [Blender](Parts/hum_adult_bottom_production_v003.blend) |

13개 원본 합계 **4,590,753정점 / 9,178,254삼각형**. 의복 속 신체와 별도 맨발을 포함한 보관 파츠 합계다.

기존 가죽 신발 v002는 좌우 각각 100,105정점 / 198,426삼각형이며 이 합계에서 제외했다. [기존 신발 원본](../Accessories/HighDetailHairShoes_v002/hum_adult_hd_hair_shoes_parts_v002.blend)을 재사용한다.

원본 13개를 전부 한 파일에 중복 저장하지 않고 조립에서 링크한다. 개별 파츠를 수정·저장한 뒤 예시를 다시 열면 반영된다. 상대 폴더 위치와 뼈 그룹 이름·순서를 유지한다.
