# 마을 금고 v001

- 마을마다 하나씩 세우는 세금 금고다. 돌 받침 위의 쇠띠 두른 나무 금고, 금빛 자물쇠, 작은 기와지붕과 동전 간판.
- [`make_village_treasury.py`](../../../../tools/blender/make_village_treasury.py)가 만들고,
  내보내기와 미리보기는 `make_travel_props.py`의 과정을 같이 쓴다.
- 정적 메시, 앞면 +Y, 원점은 바닥 가운데. 배치는 `WorldSetFieldProps.cpp`, 동작은 `FirstLevelEconomy.cpp`.
- 삼각형 1,062개, 크기 2.4×1.7m, 높이 2.7m.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_village_treasury.py -- Resources/Environment/Field/Treasury_v001
```

## 미리보기

[금고](Previews/treasury_v001.png)
