#!/usr/bin/env python3
"""Check actual inventory/firmware/wiring consistency without any hardware access."""
import csv
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]

def main():
    inventory = json.loads((ROOT / 'docs/actual-inventory.json').read_text(encoding='utf-8'))
    items = {x['id']: x for x in inventory['items']}
    assert len(items) == 20 and inventory['physical_qualified'] is False
    assert items['B02']['quantity'] == '2' and items['R04']['quantity'] == '5'
    assert items['R02']['quantity'] == '10' and items['B08']['quantity'] == '1'
    assert inventory['rgb_pixels'] == 7 and inventory['relay_interface'] == 'rbs16464_npn_sink'
    assert 'SEVEN' in items['R06']['component'] and 'RBS16464' in items['RB01']['component']
    print('PASS:20 purchased line items; two PIRs,five white LEDs,seven-pixel ring,owned relay')
    rgb = (ROOT / 'src/hardware/rgb_contract.h').read_text()
    assert re.search(r'kConfiguredPixels\s*=\s*7\s*;', rgb)
    config = (ROOT / 'include/m2_hardware_config.h').read_text()
    assert re.search(r'kStripPixelCount\s*=\s*hardware::rgb::kConfiguredPixels', config)
    assert re.search(r'kRelayInterface\s*=\s*hardware::RelayInterface::Rbs16464NpnSink', config)
    worker = (ROOT / 'src/hardware/esp_transports.cpp').read_text()
    assert 'items_[360]' not in worker and 'i < 360' not in worker
    html = (ROOT / 'web/index.html').read_text(encoding='utf-8')
    assert '7 pixels' in html and '15 pixels' not in html and 'RGB light ring' in html
    print('PASS:actual submission uses shared seven-pixel contract,NPN-sink interface and correct UI label')
    for filename, names in {
        'e2_config.h':['kHardwareIoEnabled'],
        'm2_hardware_config.h':['kSensorReadingsEnabled','kRelayHardwareEnabled','kStripHardwareEnabled'],
        'm6_hardware_config.h':['kBh1750HardwareEnabled','kLimitHardwareEnabled','kMotorHardwareEnabled'],
    }.items():
        text = (ROOT / 'include' / filename).read_text()
        for name in names:
            assert re.search(r'constexpr\s+bool\s+' + name + r'\s*=\s*false\s*;', text), name
    profile = (ROOT / 'include/commissioned_profile.h').read_text()
    assert 'hardware::uncommissioned()' in profile and 'kRecord = 0' in profile
    print('PASS:seven gates false and production commissioning defaults denied')
    with (ROOT / 'docs/wiring-connections.csv').open(encoding='utf-8-sig', newline='') as f:
        rows = list(csv.DictReader(f))
    signals = [x for x in rows if x['Reference'] == 'U1' and x['Native GPIO']]
    assert len(signals) == 16 and len({x['Native GPIO'] for x in signals}) == 16
    expected = {'E2_PIR_IN':('A3',4),'E2_LED_CTRL':('D2',5),'M2_PIR_IN':('D3',6),
        'M2_LDR':('A0',1),'RELAY1_CTRL':('D10',21),'RELAY2_CTRL':('D12',47),
        'RGB_DATA_3V3':('D4',7),'RGB_OE_CTRL':('D11',38),'M6_SDA':('A4',11),'M6_SCL':('A5',12),
        'MOTOR_IN1':('D5',8),'MOTOR_IN2':('D6',9),'MOTOR_IN3':('D7',10),'MOTOR_IN4':('D8',17),
        'LIMIT_OPEN':('A6',13),'LIMIT_CLOSED':('A7',14)}
    for x in signals:
        assert expected[x['Net']] == (x['Nano header'], int(x['Native GPIO'])), x
    pin_text = (ROOT / 'include/gpio_config.h').read_text()
    for symbol, value in {'kE2Pir':4,'kE2Led':5,'kM2Pir':6,'kM2Ldr':1,'kM2Relay1':21,'kM2Relay2':47,
        'kM2StripData':7,'kM2StripEnable':38,'kM6Sda':11,'kM6Scl':12,'kM6MotorIn1':8,
        'kM6MotorIn2':9,'kM6MotorIn3':10,'kM6MotorIn4':17,'kM6LimitOpen':13,'kM6LimitClosed':14}.items():
        assert re.search(r'\b'+symbol+r'\s*=\s*'+str(value)+r'\s*;', pin_text), symbol
    print('PASS:all16 GPIO/header/net assignments match firmware; PIRs remain distinct; LDR is ADC1')
    for endpoint in ['OPEN','CLOSED']:
        contacts = {x['Pin']:x['Net'] for x in rows if x['Reference']=='SW_'+endpoint}
        assert contacts == {'COM':'GND_STAR','NC':'LIMIT_'+endpoint,'NO':'NC_SWITCH_'+endpoint}
    hct = {x['Pin']:x['Net'] for x in rows if x['Reference']=='U2'}
    assert len(hct)==14 and hct['14 VCC']=='+5_RGB' and hct['7 GND']=='GND_STAR'
    assert all(hct[p]=='+5_RGB' for p in ['4 /OE2','10 /OE3','13 /OE4'])
    assert all(hct[p]=='GND_STAR' for p in ['5 A2','9 A3','12 A4'])
    leds = {x['Reference'] for x in rows if x['Model']=='Owned white5mm LED'}
    assert leds == {'LED'+str(i) for i in range(1,6)}
    assert all('NOT OWNED' in x['Qualification / release status'] for x in rows if x['Reference'] in ['LED6','LED7'] and x['Pin']=='A')
    assert any(x['Reference']=='REG1' and 'BLOCKED' in x['Qualification / release status'] for x in rows)
    assert any(x['Reference']=='U2' and 'BLOCKED' in x['Qualification / release status'] for x in rows)
    print('PASS:limit functions,HCT unused pins,nonduplicated LED allocation and visible blockers')
    print('PASS:source/component/wiring consistency; no electrical compatibility claim and no device access')

if __name__ == '__main__':
    main()
