# 전력량 이전과 복구

## 기존 계량값으로 시작하기

플러그에 저장된 전력량이 없을 때, 다른 계량기의 누적값을 시작값으로 쓸 수 있다. 예를 들어 기존 총량이 12.5 kWh이면 첫 설치 전에 기기 YAML에 아래 값을 추가한다. 1 kWh는 1,000,000,000 µWh다.

```yaml
substitutions:
  energy_opening_total_uwh: "12500000000"
```

오늘·어제 사용량도 옮기려면 같은 `substitutions`에 `energy_opening_today_uwh`, `energy_opening_yesterday_uwh`와 기준 날짜 `energy_opening_seoul_day`를 지정한다. 기준 날짜는 1970년 1월 1일부터 해당 한국 날짜까지 지난 일수다. 어제 값을 모르면 해당 항목을 생략한다. 플러그에 이미 저장된 값이 있으면 저장값을 우선한다. [전력량 설정](../packages/rpg-722s-energy.yaml)

설치 후 Home Assistant의 기기 페이지에서 `Energy Total`을 확인하고 에너지 대시보드에 등록한다. 기본 이름을 쓰고 MAC 주소 끝 여섯 자리가 `a1b2c3`인 플러그의 기본 센서 ID는 `sensor.ramax_rpg_722s_a1b2c3_energy_total`이다.

## 보호 기록 정비

`Storage write failed`가 나타나면 설정 저장 결과와 잠금을 확인한다. 차단 기록은 실패 후 5초마다 다시 저장한다. 해제 저장에 실패한 기기는 점멸하지 않고 잠금을 유지한다.

`Storage fault`로 시작하면 출력은 꺼지고 본체·HA에서의 잠금 해제와 보호 설정 변경이 차단된다. 먼저 연결 부하를 분리하고 저장된 파일의 복구용 사본을 확보한다. LittleFS를 마운트할 수 있다면 정비용 펌웨어에서 검증된 `/protect-v1` 사본을 복원한다. 사본이 없으면 부하를 분리한 상태에서 정비용 펌웨어로 초기 보호 설정을 기록한다. 설정 손상 여부와 실제 꺼짐을 먼저 확인하고, `ramax::protection_store.save(ramax::ProtectionRecord{})` 성공 후 정상 보호 펌웨어로 돌아온다. 이 정비 과정은 보호 파일과 보호 표식에만 쓰며, 정비용 원격 해제 동작을 정상 펌웨어에 남기지 않는다. 파일시스템 자체를 마운트할 수 없으면 전체 포맷 전에 에너지와 보호 기록을 모두 포함한 복구 사본이 필요하다.
