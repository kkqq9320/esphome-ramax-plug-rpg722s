# RAMAX RPG-722S용 ESPHome

RAMAX RPG-722S 스마트 플러그를 Home Assistant에서 제어하고 소비전력과 누적 전력량을 확인할 수 있다. 아래 설치법은 제어보드에 `RPG-72x WM V1.4`라고 인쇄된 모델 기준이다.

케이스를 여는 방법과 결선 과정은 네이버 카페 ‘모두의 스마트홈’ 글에서 볼 수 있습니다. 분해와 결선 사진을 공유해 주신 **[@3735943886](https://github.com/3735943886)님, 감사합니다.** [준비물](https://cafe.naver.com/stsmarthome/119106) · [분해](https://cafe.naver.com/stsmarthome/119107) · [결선](https://cafe.naver.com/stsmarthome/119108)

> [!WARNING]
> 이 펌웨어를 설치하면 순정 펌웨어의 **4 kW 과부하 차단과 내부 온도 85°C 차단**이 사라진다. 새 펌웨어의 고온 차단과 지속 과전력 차단은 처음 설치할 때 모두 꺼져 있다. 특히 과전력 차단은 여러 부하에서 전력 측정값을 보정하고 실제 차단을 확인하기 전이어서 기본으로 켜지 않는다. [보호 차단 설정](#보호-차단)

<a id="빠른-시작"></a>

## 펌웨어 설치법

<a id="usb-결선표"></a>

### 1. USB 어댑터와 제어보드 결선하기

**플러그를 벽 콘센트에서 뽑고 제어보드를 전원 기판에서 완전히 분리한다.** USB 어댑터도 PC에서 뺀 상태로 아래 표대로 연결한다. 앞면은 안테나를 위로 두고 왼쪽 큰 구멍을 위에서부터 1~7번으로 센다. 뒷면은 안테나가 위, 흰 버튼이 왼쪽인 방향이다.

| 한쪽 | 연결할 곳 |
|---|---|
| 어댑터 `GND` | 뒷면 `CN4` 맨 오른쪽 **위** 핀 |
| 어댑터 `+5V` | 뒷면 `CN4` 맨 오른쪽 **아래** 핀 |
| 어댑터 `TXD` | 앞면 **5번** (`RXD`) |
| 어댑터 `RXD` | 앞면 **4번** (`TXD`) |
| 앞면 **1번** (`GND`) | 앞면 **6번** (`GPIO0`)과 점퍼선으로 직접 연결 |

![CP2102 어댑터에서 같은 RAMAX 제어보드의 앞면과 뒷면까지 연결하는 네 가닥과 다운로드용 1–6번 점퍼](docs/images/usb-wiring.png)

CP2102의 TXD·RXD는 3.3 V 신호를 사용한다. `+5V`는 보드의 전원 입력(VIN)에만 연결한다. 어댑터의 `DTR`과 `3V3`은 비워 둔다.

### 2. USB를 PC에 꽂고 ESPHome 앱 열기

1. 앞면 **1번과 6번을 연결한 채** CP2102를 PC의 USB 포트에 꽂는다. 제어보드가 펌웨어를 받을 수 있는 다운로드 모드로 켜진다.
2. 같은 PC에서 Chrome 또는 Edge로 Home Assistant를 연다. **설정 → 앱 → 앱 스토어 → ESPHome Device Builder → 설치 → 시작 → 웹 UI 열기**를 누른다. 이미 설치했다면 앱의 웹 UI를 연다. [ESPHome 앱 설치 안내](https://esphome.io/install/)

<details>
<summary>처음 덮어쓰기 전에 순정 펌웨어 백업하기</summary>

순정으로 복원하려면 이 플러그의 플래시 전체(2 MiB)를 보관한다. PC에 esptool 5가 설치되어 있으면 아래 명령에서 `COM3`을 CP2102의 실제 포트로 바꿔 실행한다.

```sh
python -m esptool --chip esp8266 --port COM3 --baud 115200 --before no-reset --after no-reset-stub read-flash 0 0x200000 rpg-722s-stock-1.bin
python -m esptool --chip esp8266 --port COM3 --baud 115200 --before no-reset --after no-reset-stub read-flash 0 0x200000 rpg-722s-stock-2.bin
```

두 읽기 사이에는 1번과 6번 점퍼를 유지한 채 USB를 뺐다가 다시 꽂는다. 두 파일 크기가 각각 2,097,152바이트이고 SHA-256이 같으면 백업을 보관한다. 펌웨어를 쓰기 전에 USB를 한 번 더 뺐다가 꽂는다.

</details>

<a id="github-패키지로-사용"></a>

### 3. 기기 YAML에 RAMAX 패키지 붙여넣기

1. Device Builder에서 **New Device → New Device Setup**을 누른다. 첫 기기의 이름은 `ramax-rpg-722s`로 입력한다. 여러 대를 추가한다면 이 단계에서는 YAML 파일명이 겹치지 않도록 `ramax-living-room`처럼 위치별 이름을 쓴다. 집의 **2.4 GHz** Wi-Fi와 칩 종류 **ESP8266**을 고르고, 바로 설치할지 물으면 **Skip**을 누른다.
2. 새 기기 카드에서 **Edit**를 누른다. 원래 YAML의 `wifi:` 아래에서 `ssid`와 `password`가 아래 예시와 같은지 확인한다. 다르면 그 두 줄을 메모장에 잠시 보관한다.
3. 편집기에 **앱이 만든 `api:`부터 그 아래 들여쓴 `encryption:`과 `key:`까지** 남기고 나머지를 지운다. 아래 기본 YAML을 복사해 **남겨 둔 블록 다음 빈 줄**에 붙여 넣는다. `esphome:`은 맨 왼쪽에서 시작한다. [설치용 YAML 복사](examples/device-builder.yaml)

두 이름에는 플러그마다 별도 식별 코드를 입력할 필요가 없다. RAMAX 패키지가 부팅할 때 MAC 주소 끝 여섯 자리를 자동으로 붙인다. 예를 들어 아래 값을 그대로 쓰고 MAC 끝이 `a1b2c3`이면 네트워크 이름은 `ramax-rpg-722s-a1b2c3`, Home Assistant 표시 이름은 `RAMAX RPG-722S a1b2c3`가 된다. 표시 이름에는 `거실 플러그`처럼 설치 위치를 써도 된다.

```yaml
esphome:
  # 두 이름 모두 MAC 주소 끝 6자리가 자동으로 붙으므로 식별 코드는 생략한다.
  # 네트워크 이름. 영문 소문자·숫자·하이픈(-)으로 1~24자를 입력한다.
  name: ramax-rpg-722s
  # Home Assistant 표시 이름. 한글·영문·공백 사용 가능, / 제외, 입력값은 UTF-8 기준 최대 120바이트.
  friendly_name: RAMAX RPG-722S

packages:
  ramax: github://kkqq9320/esphome-ramax-plug-rpg722s/rpg-722s.yaml@v1.0.0

wifi:
  ssid: !secret wifi_ssid
  password: !secret wifi_password

# 기본값을 바꾸려면 'substitutions:'와 바꿀 항목 앞의 '# '를 지운다.
# substitutions:
#   update_interval: 30s          # 내부 온도·전력량 등 일반 센서의 보고 간격
#   power_min_interval_s: 10      # 전력이 변해도 직전 보고 후 기다릴 최소 시간(초)
#   power_update_interval_s: 60   # 전력 변화가 작아도 다시 보고할 최대 간격(초)
#   power_reportable_change_w: 3  # 직전 보고값과 비교해 조기 보고할 최소 변화량(W)
#
#   wifi_manual_ip:               # 고정 IP를 쓸 때만 이 줄과 아래 네 줄의 주석을 함께 해제
#     static_ip: 192.168.0.101
#     gateway: 192.168.0.1
#     subnet: 255.255.255.0
#     dns1: 192.168.0.1
```

원래 Wi-Fi 두 줄이 예시와 달랐다면 `wifi:` 아래의 두 줄을 원래 값으로 바꾼다. **Save → 기기 카드의 ⋮ → Validate**를 누른다. `packages:` 한 줄 아래의 주소에서 RAMAX 보드 설정을 가져오며, 무선 업데이트에도 앱이 만든 기기 키가 적용된다.

### 4. USB로 설치하고 Home Assistant에 추가하기

1. 기기 카드에서 **Install → Plug into this computer**를 선택한다. 포트 선택 창에서 **CP2102**를 선택하고 설치한다. 앱이 펌웨어를 빌드하고 PC의 USB를 통해 제어보드에 쓴다. 완료되면 3번으로 간다.
2. 다운로드 안내가 뜨면 **Download project**로 펌웨어 파일을 받은 뒤 같은 PC에서 **Open ESPHome Web → Connect → CP2102 → Install**을 누른다. 방금 받은 파일을 선택해 설치한다. [ESPHome Web](https://web.esphome.io/)
3. **설치 완료**가 뜨면 PC에서 USB를 먼저 뽑는다. **1번과 6번 사이 점퍼**와 어댑터 선 네 가닥을 모두 제거한다. 제어보드를 전원 기판에 다시 끼워 케이스를 닫고 플러그를 벽 콘센트에 꽂는다.
4. Home Assistant의 **설정 → 기기 및 서비스 → 발견됨**에서 플러그를 추가한다. 목록에 없으면 **통합 구성요소 추가 → ESPHome**에서 공유기에 표시된 플러그 IP와 포트 `6053`을 입력한다. 키를 요청하면 Device Builder에서 **Edit**를 열어 남겨 둔 `api.encryption.key` 값을 복사해 입력한다. `!secret`으로 표시된 경우에는 앱의 **Secrets**에서 그 이름의 값을 복사한다. [Home Assistant ESPHome 통합](https://www.home-assistant.io/integrations/esphome/)
5. 기기 페이지에 `Plug` 스위치와 `Power` 센서가 보이면 연결된 것이다. 다음 업데이트부터는 같은 기기 카드에서 **Install → Wirelessly**를 선택한다.

## 설치 후 사용하기

[플러그 웹 화면](#플러그-웹-화면) · [센서 목록](#설치-후-확인할-센서) · [콘센트와 정전 후 동작](#콘센트와-정전-후-동작) · [상태 표시등](#상태-표시등) · [보호 차단](#보호-차단) · [Wi-Fi 복구](#wi-fi-복구) · [전력 사용량](#home-assistant에서-전력-사용량-보기) · [고정 IP](#dhcp와-고정-ip) · [WOL 버튼 추가](#기기-yaml에-wol-버튼과-스크립트-추가하기)

### 플러그 웹 화면

플러그와 같은 집 네트워크에서 Home Assistant의 **해당 플러그 → 기기 정보 → 기기 방문**을 누른다. 브라우저 주소창에 `http://<플러그 IP>/`를 입력해도 된다. IP는 기기 페이지의 **진단 → Wi-Fi IP Address** 또는 공유기의 접속 기기 목록에서 확인한다. 이 주소에 접속하면 별도 로그인 없이 콘센트를 조작할 수 있다.

| 화면 항목 | 사용 방법 |
|---|---|
| **Device alias** | 상단의 모델명과 MAC 주소를 확인하고 `거실 TV`처럼 설치 위치를 입력한 뒤 **Save**를 누른다. 저장한 별칭은 브라우저 탭에도 표시된다. |
| **Plug** | **Turn on**을 누르면 콘센트가 켜지고, **Turn off**를 누르면 꺼진다. |
| **Power** · **Internal Temperature** | 연결한 기기의 현재 소비전력 추정값(W)과 플러그 내부 온도(°C)를 확인한다. |
| **Energy Today** · **Energy Yesterday** · **Energy Total** | 오늘, 어제, 누적 전력 사용량을 kWh로 확인한다. |
| **Status LED** · **Child Lock** | 표시등을 켜거나 끈다. **Child Lock**을 켜면 본체 버튼을 짧게 눌러도 콘센트 상태가 유지된다. 웹에서는 계속 켜고 끌 수 있다. |
| **Power On Behavior** | 정전 후 전원이 돌아왔을 때의 동작을 **Restore**(이전 상태 유지), **Off**(끄기), **On**(켜기) 중에서 고른다. |
| **Configuration → Protection** | **High temperature cutoff**에 온도(°C)를, **Sustained power cutoff**에 전력(W)과 지속 시간(초)을 입력한다. 사용할 항목을 체크하고 해당 **Apply**를 누른 뒤 **Saved**를 확인한다. |

보호 차단으로 콘센트가 잠기면 **Last Protection Trip**에서 원인을, **Protection Status**에서 현재 상태를 확인한다. 원인을 해소한 뒤 Home Assistant나 본체 버튼으로 잠금을 해제한다. [차단 사유 확인과 잠금 해제](#차단-사유-확인과-잠금-해제)

<a href="docs/images/plug-web.png"><img src="docs/images/plug-web.png" width="600" alt="실제 플러그 웹 화면. 위쪽에는 센서와 콘센트 조작 버튼이, 아래쪽에는 고온·과전력 보호 설정이 있다. MAC 주소와 IP 주소는 가렸다."></a>

<a id="센서"></a>

### 설치 후 확인할 센서

Home Assistant에서 **설정 → 기기 및 서비스 → ESPHome → 해당 플러그**를 열면 기본 센서 10개를 볼 수 있다. 표 마지막의 진단 센서 2개는 같은 기기 페이지에서 필요할 때 활성화할 수 있다.

기본 이름을 쓰고 MAC 주소 끝 여섯 자리가 `a1b2c3`이면 표의 `*`는 `ramax_rpg_722s_a1b2c3`가 된다. 예를 들어 소비전력 센서의 기본 ID는 `sensor.ramax_rpg_722s_a1b2c3_power`다. 자동화에 사용할 때는 해당 센서의 설정에서 실제 엔티티 ID를 복사한다.

| 엔티티 ID | Home Assistant 센서 이름 | 단위 또는 표시값 | 확인할 내용 | 기본 상태 |
|---|---|---|---|---|
| `sensor.*_power` | `Power` | W | 연결한 기기의 현재 소비전력 추정값 | 활성 |
| `sensor.*_energy_today` | `Energy Today` | kWh | 오늘 사용한 전력량 | 활성 |
| `sensor.*_energy_yesterday` | `Energy Yesterday` | kWh | 어제 사용한 전력량 | 활성 |
| `sensor.*_energy_total` | `Energy Total` | kWh | 총 누적 전력량 · 에너지 대시보드에 등록할 센서 | 활성 |
| `sensor.*_internal_temperature` | `Internal Temperature` | °C | 플러그 내부 온도 | 활성 |
| `binary_sensor.*_protection_locked` | `Protection Locked` | 켜짐(잠김) / 꺼짐(잠금 없음) | 플러그의 보호 잠금 여부 | 활성 |
| `sensor.*_protection_status` | `Protection Status` | 상태 문구 | 현재 보호 상태와 잠금 해제 가능 여부 | 활성 |
| `sensor.*_last_protection_trip` | `Last Protection Trip` | 차단 사유와 당시 측정값(고온·과전력 차단 시) | 마지막 보호 차단 사유 | 활성 |
| `sensor.*_wi_fi_signal` | `Wi-Fi Signal` | dBm | 플러그가 수신하는 Wi-Fi 신호 세기 | 활성 |
| `sensor.*_wi_fi_ip_address` | `Wi-Fi IP Address` | IPv4 주소 | 집 Wi-Fi에서 받은 플러그 주소 | 활성 |
| `sensor.*_thermistor_adc` | `Thermistor ADC` | counts | 온도로 환산하기 전의 센서 판독값 | 비활성 |
| `sensor.*_cf_pulse_rate` | `CF Pulse Rate` | pulses/min | 소비전력으로 환산하기 전의 분당 펄스 수 | 비활성 |

### 콘센트와 정전 후 동작

무선 업데이트 중에는 Home Assistant가 일시적으로 연결 끊김을 표시한다. 업데이트와 소프트웨어 재시작 때에는 콘센트의 래칭 접점을 그대로 두고 플래시에 저장한 마지막 명령 상태를 표시한다. 버튼·웹·HA로 상태를 전환할 때는 코일에 40ms 신호를 보내고 구동 핀을 끈 뒤 명령 처리를 마친다. 켜짐과 꺼짐을 번갈아 반복하는 자동화는 전환할 때마다 같은 플래시 섹터를 다시 쓴다.

웹 화면과 Home Assistant에서 `Power On Behavior`로 정전 후 동작을 선택한다. 기본값 `Restore`는 접점 위치를 유지하고 마지막 상태를 표시한다. `Off`와 `On`은 전원이 다시 들어와 제어보드가 부팅한 뒤 각각 끄기와 켜기를 요청한다. 선택값을 바꾸는 순간에는 콘센트 상태가 유지된다. 정전 전 켜져 있었다면 `Off`도 제어보드가 끄기 신호를 보내기 전까지 잠시 통전될 수 있다.

### 보호 차단

고온 차단과 지속 과전력 차단은 처음에는 모두 꺼져 있다. 다음 두 화면은 같은 플러그에 설정을 저장한다.

- **Home Assistant → 기기 → RAMAX RPG-722S → 구성**에서 고온 차단은 `Protection Temperature Limit`을 입력한 뒤 `High Temperature Protection`을 켠다. 과전력 차단은 `Protection Power Limit`과 `Protection Power Duration`을 입력한 뒤 `Sustained Power Protection`을 켠다. 아래 범위와 단위에 맞는 값은 입력 즉시 저장된다. 범위를 벗어나거나 과전력 시간을 5초 단위로 입력하지 않으면 기존 값이 유지된다. 기준을 비우려면 해당 보호를 끄고 0을 입력한다.
- **플러그 웹 → Configuration → Protection**에서 기준과 사용 여부를 함께 변경하고 **Apply**를 누른다. `Saved`가 표시되면 저장이 끝난다.

| 설정 | 동작 |
|---|---|
| High temperature cutoff | 1~82°C. 10초마다 읽은 온도가 기준 이상이면 첫 측정에서 끈다. 온도 오류는 첫 회에 경고하고 두 번 연속이면 끈다. |
| Sustained power cutoff | 1~4,000 W, 5~300초(5초 단위). 첫 기준 이상 측정부터 지정 시간이 흐른 뒤에도 새 측정이 계속 기준 이상이면 끈다. 중간 정상값이나 측정 공백은 시간을 초기화한다. 실기 보호 시험은 부하를 빼고 진행했다. 부하를 연결한 과전력 차단은 미확인이다. |

#### 차단 사유 확인과 잠금 해제

1. 플러그 웹의 **Configuration → Protection** 또는 HA 기기 페이지의 **진단**에서 `Last Protection Trip`을 확인한다. 가장 최근의 차단 사유와 고온·과전력 차단 당시의 측정값이 남는다. `Protection Locked`는 잠금 여부를 표시한다.
2. 고온·온도 오류로 잠겼다면 `Protection Status`에 표시된 해제 온도(차단 기준보다 5°C 낮음)를 확인한다. 최근 12초 이내의 정상 측정값이 그 온도 이하이면 `Locked: ready to unlock`으로 바뀐다. 과전력으로 차단됐다면 연결한 부하를 확인한다.
3. HA 기기 페이지의 **구성 → Unlock Protection**을 누르거나 **본체 버튼을 3초 안에 짧게 세 번** 누른다. 두 방법 모두 같은 조건을 검사한다. 해제되면 콘센트 출력은 꺼진 상태로 유지된다. [잠금 해제 확인 점멸](#상태-표시등)이 끝난 뒤 다시 켤 수 있다.

웹에서는 보호 기준을 바꾸거나 상태를 볼 수 있다. 보호 기능을 끄거나 기준을 바꿔도 이미 걸린 잠금은 유지되고, 잠금을 풀어도 마지막 차단 기록은 남는다.

정상 재시작·OTA 뒤에는 잠금이 없는 래칭 릴레이의 접점 상태를 유지한다. 고온 보호가 켜져 있으면 첫 정상 온도까지 새 켜기 요청을 막고, 보호 잠금이 있으면 정전 복구 설정보다 끄기를 우선한다. 펌웨어가 정상 실행되는 동안 Wi-Fi와 HA 연결 없이 판정한다. [저장 오류 정비](docs/energy-migration.md#보호-기록-정비)

### 본체 버튼 잠금

`Child Lock`을 켜면 짧게 눌러도 콘센트 상태가 유지된다. 웹 화면과 Home Assistant에서는 계속 켜고 끌 수 있다. 잠금 기본값은 꺼짐이며, 잠금과 정전 후 동작 설정은 플러그에 저장된다.

보호 차단과 어린이 잠금이 모두 풀려 있으면 짧은 누름(0.04~0.8초)은 손을 뗀 뒤 약 20 ms의 접점 안정화 시간을 거쳐 콘센트를 전환한다. 0.8초를 넘겨 누르다가 Wi-Fi 복구 시간 전에 놓으면 콘센트 상태를 유지한다.

### Wi-Fi 복구

1. 플러그 본체 버튼을 **6초간** 눌렀다가 뗀다. 집 Wi-Fi에 90초 동안 연결되지 않으면 복구 Wi-Fi가 자동으로 열린다.
2. 휴대폰에서 `RAMAX-RPG-722S-XXXXXX`에 접속한다. 비밀번호는 `RAMAX_`에 이름 끝의 여섯 글자를 그대로 붙인 값이다. 예를 들어 이름이 `RAMAX-RPG-722S-00ABCD`이면 비밀번호는 `RAMAX_00ABCD`다.
3. 휴대폰의 네트워크 로그인 창을 열거나 브라우저에서 `http://192.168.4.1/`에 접속한다. 집의 2.4 GHz Wi-Fi 이름과 비밀번호를 입력하고 **Connect**를 누른다. 플러그가 연결되면 휴대폰도 집 Wi-Fi로 돌아간다.

[복구 중 표시등 확인](#상태-표시등) · [Wi-Fi 연결 실패와 재시도](docs/wifi-recovery.md#잘못-입력했거나-접속만-시험할-때)

### 상태 표시등

`Status LED`는 기본으로 켜져 있다. 플러그 웹 화면이나 Home Assistant에서 이 설정을 바꿔도 콘센트 출력은 그대로 유지된다.

| 본체에서 보이는 LED | 의미 |
|---|---|
| 파랑이 계속 켜짐 | 콘센트 출력이 켜져 있다. |
| 빨강이 계속 켜짐 | 콘센트 출력이 꺼져 있다. |
| 한 색이 0.5초 켜지고 0.5초 꺼짐 | 기본 설정에서는 복구 Wi-Fi가 열렸다는 뜻이다. `Wi-Fi Reconnect Blink`를 켜면 집 Wi-Fi에 다시 연결할 때도 깜빡인다. 출력이 꺼져 있으면 빨강, 켜져 있거나 아직 상태를 모르면 파랑이다. |
| 빨강 → 파랑이 3회 반복됨 (총 1.2초) | 보호 잠금이 풀렸다는 표시다. `Status LED`를 꺼 두었거나 Wi-Fi 연결 표시가 깜빡이는 중에도 이 패턴이 먼저 보인다. |
| 두 LED가 모두 꺼짐 | `Status LED`를 끄면 평소와 Wi-Fi 복구 중에 모두 소등한다. 표시를 켜 두어도 부팅 직후 출력 상태를 확인하기 전에는 잠시 꺼져 있을 수 있다. |

기본 설정에서는 집 Wi-Fi에 다시 연결하는 동안에도 콘센트 출력 색을 유지한다. 재연결 중에 깜빡이게 하려면 Home Assistant의 플러그 기기 페이지에서 비활성 상태인 진단 스위치 **Wi-Fi Reconnect Blink**를 활성화한 뒤 스위치를 켠다.

`Status LED`를 바꾸면 표시등은 바로 반응한다. 전원을 뽑아도 설정이 유지되도록 플래시에 저장되기까지는 기본 약 1분이 걸릴 수 있다. [표시등 핀 배치(파랑 GPIO13·빨강 GPIO15)](packages/rpg-722s.yaml)

### Home Assistant에서 전력 사용량 보기

플러그가 GPIO14 펄스를 5초마다 모아 `Energy Total`, `Energy Today`, `Energy Yesterday`를 kWh로 표시한다. 플러그 웹 화면은 소수 둘째 자리까지 표시하며 장부는 µWh 단위로 보존한다. ESPHome 기기를 HA에 연결하면 세 센서가 기기 페이지에 나타난다. 별도의 `utility_meter` 설정은 필요 없다. 에너지 대시보드에는 [센서 목록](#설치-후-확인할-센서)의 `Energy Total`을 사용한다. 기존 자동화에 맞춰 센서 ID를 바꾸려면 HA의 엔티티 설정에서 변경한다.

총량은 시각을 받기 전에도 증가한다. 일별 센서는 SNTP로 시각을 받은 뒤 한국 날짜에 맞춰 표시한다. 부팅 후 시각이 정해지기 전의 사용분은 처음 확인된 날짜에 포함한다. 첫날에는 어제 값이 비어 있다. 이틀 이상 전원이 끊겼으면 재연결한 날의 어제 사용량은 0이다.

플러그는 [LittleFS 저장 설정](packages/rpg-722s-energy-storage.yaml)에 따라 5분마다 변경된 누적값과 날짜를 파일 하나에 함께 저장한다. 44 KiB 전용 공간에서 쓰기를 분산하며 릴레이 설정 구역의 위치는 그대로다. 갑자기 전원이 끊기면 약 5분 이내의 미저장 사용분이 빠질 수 있다. 정상 재시작과 OTA 직전에는 마지막 펄스를 읽고 변경분을 한 번 더 저장한다. HA의 장기 통계는 `Energy Total`의 증가와 저장값 복원에 따른 감소를 모두 반영한다.

기존 계량값을 옮길 때는 기기 YAML에서 [전력량 설정](packages/rpg-722s-energy.yaml)의 `energy_opening_*` 값을 지정한다. 사용량 단위는 µWh이며 날짜는 1970-01-01부터 센 한국 달력의 일수다. 저장된 기기 값이 있으면 그 값을 우선한다. 새 설치는 기본값 0으로 시작한다. [기존 전력량 이전과 보호 기록 정비](docs/energy-migration.md)

### 소비전력과 내부 온도의 측정 기준

`Power`는 5초마다 BL0937의 분당 펄스 수에 `watts_per_pulse_per_minute`를 곱한다. 기본 계수 0.125는 한 기기에서 태블릿을 충전하며 기준 멀티탭의 평균 40.8 W와 RAMAX의 평균 326.4 pulses/min을 차례로 비교한 값이다. 다른 부하에서의 오차는 미확인이다. 기기별로 보정할 때는 기기 YAML의 `substitutions`에서 계수를 지정한다. 전압(V)과 전류(A)는 CF1·SEL 배선이 확인되지 않아 제공하지 않는다.

`Internal Temperature`는 10초마다 A0를 읽어 순정 보드의 변환표로 내부 온도를 계산하고 1°C 단위로 표시한다. A0가 변환표의 최저 경계인 26카운트보다 낮으면 온도는 알 수 없음으로 표시된다. 표시 온도의 절대 정확도는 기준 온도계로 검증하지 않았다. 두 진단 센서가 비활성이어도 플러그는 온도와 소비전력을 계속 계산한다.

<a id="자동-발견과-보고-주기"></a>

### 전력 보고 설정

일반 센서(내부 온도·전력량·수치 진단값)는 기본 30초마다 HA에 보고한다. `Power`는 5초마다 측정해 첫 값을 바로 보낸다. 그 뒤에는 직전 보고값에서 3 W 이상 변하면 마지막 보고 후 최소 10초가 지났을 때 최신값을 보낸다. 변화가 작아도 마지막 보고 후 60초가 되면 다시 보낸다.

[설치용 YAML](examples/device-builder.yaml)에서 `# substitutions:`와 바꿀 항목 앞의 `# `를 지운 뒤 값을 수정한다. 이미 `substitutions:`를 쓰고 있다면 그 아래에서 해당 항목만 켠다. 아래는 기본값이다.

```yaml
substitutions:
  update_interval: 30s          # 일반 센서 보고 간격
  power_min_interval_s: 10      # 전력 보고 최소 간격(초)
  power_update_interval_s: 60   # 전력 보고 최대 간격(초)
  power_reportable_change_w: 3  # 조기 보고할 최소 변화량(W)
```

예를 들어 **0초에 15 W**를 보냈다면 다음과 같이 보고한다.

| 이후 측정값 | HA에 보내는 시점 |
| --- | --- |
| 15 W가 계속 유지됨 | **60초 시점**에 15 W를 다시 보낸다. |
| 5초에 16.5 W가 되고 계속 유지됨 | 변화가 1.5 W이므로 기본 최대 간격인 **60초 시점**에 16.5 W를 보낸다. 최대 간격을 10초로 바꾸면 **10초 시점**에 보낸다. |
| 5초에 18 W가 되고 10초에도 18 W임 | 변화가 3 W이고 최소 간격이 끝난 **10초 시점**에 18 W를 보낸다. 이때부터 18 W가 새 기준이고, 계속 일정하면 다음 보고는 70초 시점이다. |
| 5초에 18 W가 측정됐지만 최소 간격이 끝날 때 최신 측정값은 15 W임 | 마지막 보고값과 같아서 중간의 18 W는 보내지 않는다. |

기본 보정값에서는 5초 동안 펄스 한 개 차이가 약 1.5 W여서 변화량을 1 W로 낮추면 작은 흔들림도 자주 보고할 수 있다. 이 플러그는 `force_update` 기본값을 사용하므로 같은 값과 속성을 다시 보내도 HA Recorder에 전력 상태 이력이 매번 한 줄씩 추가되지는 않는다. [ESPHome 센서 설정](https://esphome.io/components/sensor/#base-sensor-configuration)

보호 판정용 전력은 5초, 온도는 10초마다 측정한다. 전력량 누적과 5분 플래시 저장은 보고 주기와 독립적으로 동작한다.

### DHCP와 고정 IP

DHCP를 쓰거나 공유기에서 IP를 예약하면 기기 YAML의 `wifi_manual_ip:`와 그 아래 네 줄은 모두 주석으로 둔다. 플러그에 고정 IP를 지정할 때만 이 다섯 줄 앞의 `# `를 지우고 아래처럼 주소를 적는다. `substitutions:`도 주석이라면 함께 해제한다.

```yaml
substitutions:
  wifi_manual_ip:
    static_ip: 192.168.0.101
    gateway: 192.168.0.1
    subnet: 255.255.255.0
    dns1: 192.168.0.1
```

플러그마다 DHCP 자동 할당 범위 밖의 빈 주소를 고르고 게이트웨이·서브넷 마스크·DNS를 집 네트워크에 맞춘다. 고정 IP로 바꾸는 무선 설치에서 `wifi.use_address`는 **지금 플러그에 접속할 주소**다. 기기 YAML의 기존 설정에 따라 다음처럼 쓴다.

- **MAC 끝 여섯 자리를 포함한 전체 호스트 이름을 쓰는 경우** 그 이름으로 플러그에 접속할 수 있으면 설치 전후에 그대로 둔다.
- **IP 주소를 쓰는 경우** 현재 접속되는 IP로 설치하고, 설치 후 값을 새 고정 IP로 바꾼다.
- **`use_address`가 없었던 경우** 설치 동안만 현재 IP를 적는다. 설치가 끝나면 이번에 추가한 `use_address` 줄을 지운다. 다음 무선 업데이트에는 위 예시의 `static_ip`가 쓰인다.

DHCP로 돌아갈 때는 `wifi_manual_ip:`와 주소 네 줄을 다시 주석 처리한다. 다른 설정도 모두 주석이면 `substitutions:`도 주석 처리한다. 전체 호스트 이름이나 현재 고정 IP로 설치한다. 이후에도 IP로 업데이트하려면 공유기에서 새로 할당한 주소를 확인해 `use_address`에 적는다. [ESPHome 고정 IP 설정](https://esphome.io/components/wifi/#manual-ips)

고정 IP는 기기 YAML에 지정한 집 Wi-Fi에 적용된다. [복구 화면](#wi-fi-복구)에서 저장한 새 Wi-Fi 연결은 DHCP를 쓴다. 새 네트워크에도 고정 IP를 쓰려면 기기 YAML의 주소와 Wi-Fi 정보를 함께 바꿔 다시 빌드한다.

### 여러 대를 구분하고 업데이트하기

1. Device Builder에서는 플러그별로 YAML 파일명을 구분하고 각 기기에 생성된 API 키를 유지한다. YAML 안의 `name`과 `friendly_name`은 여러 대에 같은 값을 써도 된다.
2. [플러그 웹 화면](#플러그-웹-화면)에서 각 플러그에 설치 위치를 별칭으로 저장한다. 별칭을 지우려면 입력란을 비워 저장한다.
3. 무선 업데이트 전에 모델명·MAC과 대상 주소를 대조한다. 기기별 YAML의 `wifi.use_address`에 전체 호스트 이름(예: `ramax-rpg-722s-a1b2c3.local`)이나 해당 플러그의 고정·예약 IP를 지정한다.

ESPHome Device Builder에서는 **Device Info → IP Address**에서 플러그 주소를 확인할 수 있다. 복구 Wi-Fi에 연결하면 [집 Wi-Fi 설정 화면](#wi-fi-복구)이 열린다.

### 기기 YAML에 WOL 버튼과 스크립트 추가하기

GitHub 패키지를 그대로 쓰면서 내 플러그에 기능을 추가할 수 있다. 소스를 따로 내려받을 필요 없이 기기 YAML에 아래 내용을 추가한다. 이미 `button:`이나 `script:`가 있으면 그 목록에 새 항목을 붙이고, `id`는 기존 항목과 겹치지 않게 정한다.

```yaml
button:
  - platform: wake_on_lan
    id: my_wake_pc
    name: "PC 깨우기"
    target_mac_address: "02:11:22:33:44:55"
  - platform: template
    name: "10초 뒤 PC 깨우기"
    on_press:
      - script.execute: my_wake_pc_later

script:
  - id: my_wake_pc_later
    then:
      - delay: 10s
      - button.press: my_wake_pc
```

`target_mac_address`에 깨울 PC의 네트워크 어댑터 MAC 주소를 넣고 PC에서 Wake-on-LAN(WOL)을 활성화한다. 펌웨어를 다시 빌드해 설치하면 Home Assistant에 버튼 두 개가 생긴다. 첫 버튼은 플러그에서 즉시 WOL 패킷을 보내고, 둘째 버튼은 플러그의 스크립트를 실행해 10초 뒤에 보낸다. [ESPHome WOL 버튼](https://esphome.io/components/button/wake_on_lan/) · [ESPHome 스크립트](https://esphome.io/components/script/)

### 공용 패키지를 직접 수정할 때

저장소에서 소스를 고치고 빌드할 때는 [개발용 YAML](dev/ramax-rpg-722s.yaml)을 사용한다. 이 파일은 로컬의 `rpg-722s.yaml`을 읽는다. `dev/secrets.yaml`에 `wifi_ssid`, `wifi_password`, `ramax_api_key`를 설정한다. 개발 예시에서 무선 업데이트는 `ramax_api_key`를 사용한다. Home Assistant 연결에도 암호화를 쓰려면 개발용 YAML의 `api:` 아래 두 줄의 주석을 해제한다.

버튼 동작, 센서 계산식, 웹 화면을 바꾸려면 [설치할 태그의 소스 ZIP](https://github.com/kkqq9320/esphome-ramax-plug-rpg722s/archive/refs/tags/v1.0.0.zip)을 받아 압축을 푼다. 앱이 만든 기기 YAML 옆에 같은 태그의 [공용 패키지](rpg-722s.yaml), [packages/](packages/), [web/](web/)을 원래 구조대로 둔다. 기존 GitHub 패키지 사용자는 앱에서 기기 YAML의 `packages`만 아래와 같이 바꾼 뒤 **Install**을 누른다.

```yaml
packages:
  plug: !include rpg-722s.yaml
```

[WOL 버튼처럼 기기 하나에 기능을 추가](#기기-yaml에-wol-버튼과-스크립트-추가하기)할 때는 기기 YAML에 원하는 항목을 추가한다.

### 다른 폴더의 `secrets.yaml` 사용

기기 YAML의 `!secret wifi_ssid`는 같은 폴더의 `secrets.yaml`에서 이름을 찾는다. 이미 상위 폴더에 Wi-Fi 정보가 있다면 기기 YAML 옆의 `secrets.yaml`에 아래 한 줄을 넣는다. 기존 항목이 있으면 그대로 두고 포함 줄을 추가한다.

```yaml
<<: !include ../secrets.yaml
```

경로는 이 줄을 적은 파일을 기준으로 한다. 기기 YAML에서는 `!secret wifi_ssid`처럼 기존 항목 이름을 쓴다. [ESPHome 비밀값 파일 공유](https://esphome.io/guides/faq/#how-do-i-use-my-home-assistant-secrets-yaml-file)

[버전별 변경 기록](CHANGELOG.md)
