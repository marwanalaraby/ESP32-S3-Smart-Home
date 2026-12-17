#!/usr/bin/env python3
"""Check the Nano source/build contract without opening any hardware port."""
import configparser
import copy
import json
from pathlib import Path
import re
import struct
import subprocess
from platformio.package.manager.tool import ToolPackageManager
from run_host_tests import find_compiler

ROOT=Path(__file__).resolve().parents[1]


def manifest_valid(m):
    b=m.get('build', {}); a=b.get('arduino', {}); u=m.get('upload', {})
    flags=b.get('extra_flags', [])
    return (b.get('mcu')=='esp32s3' and b.get('core')=='esp32' and
            b.get('variant')=='waveshare_esp32_s3_nano' and b.get('variants_dir')=='variants' and
            a.get('memory_type')=='qio_opi' and a.get('partitions')=='default_16MB.csv' and
            b.get('flash_mode')=='qio' and b.get('f_flash')=='80000000L' and
            u.get('flash_size')=='16MB' and u.get('maximum_size')==0x640000 and
            u.get('protocol')=='esptool' and
            all(f in flags for f in ('-DBOARD_HAS_PSRAM','-DARDUINO_USB_MODE=1',
                                     '-DARDUINO_USB_CDC_ON_BOOT=1','-DARDUINO_WAVESHARE_ESP32_S3_NANO')) and
            not any('PIN_REMAP' in f or 'DFU_ON_BOOT' in f for f in flags))


def compiler_probes():
    compiler=find_compiler()
    folder=ROOT/'.pio/host-tests/board-contract'; folder.mkdir(parents=True,exist_ok=True)
    variant=(ROOT/'variants/waveshare_esp32_s3_nano/pins_arduino.h').as_posix()
    includes=f'#include "{variant}"\n#include "gpio_config.h"\n'
    good_macros='\n'.join('#define '+x for x in (
        'SMART_HOME_TARGET_NANO 1','ARDUINO_WAVESHARE_ESP32_S3_NANO 1','BOARD_HAS_PSRAM 1',
        'ARDUINO_USB_MODE 1','ARDUINO_USB_CDC_ON_BOOT 1','CONFIG_SPIRAM_MODE_OCT 1',
        'CONFIG_ESPTOOLPY_FLASHMODE_QIO 1','digitalPinToGPIONumber(p) (p)'))+'\n'
    cases=[
        ('native contract',good_macros+includes+'#include "target_contract.h"\n',True,''),
        ('variant refuses remapping','#define BOARD_HAS_PIN_REMAP 1\n'+includes,False,'native GPIO numbering'),
        ('pin config refuses remapping','#define BOARD_HAS_PIN_REMAP 1\n#include "gpio_config.h"\n',False,'Smart Home pins require'),
        ('target refuses wrong USB',good_macros.replace('ARDUINO_USB_MODE 1','ARDUINO_USB_MODE 0')+includes+'#include "target_contract.h"\n',False,'native USB Serial/JTAG CDC'),
        ('target refuses QSPI PSRAM',good_macros.replace('CONFIG_SPIRAM_MODE_OCT 1','CONFIG_SPIRAM_MODE_OCT 0')+includes+'#include "target_contract.h"\n',False,'octal PSRAM SDK'),
    ]
    for index,(name,source,success,reason) in enumerate(cases):
        path=folder/f'probe{index}.cpp';path.write_text(source,encoding='utf-8')
        if compiler.is_msvc:
            cmd=[compiler.path,'/nologo','/std:c++14','/c','/I'+str(ROOT/'include'),str(path),'/Fo'+str(folder/f'probe{index}.obj')]
        else:
            cmd=[compiler.path,'-std=c++11','-c','-I'+str(ROOT/'include'),str(path),'-o',str(folder/f'probe{index}.o')]
        result=subprocess.run(cmd,cwd=folder,env=compiler.environment,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,errors='replace')
        assert (result.returncode==0)==success and (success or reason in result.stdout),name
        print('PASS: compiler probe:',name)


def main():
    config=configparser.ConfigParser(interpolation=None);config.read(ROOT/'platformio.ini',encoding='utf-8')
    assert config['platformio']['default_envs']=='waveshare_nano_m'
    nano=config['env:waveshare_nano_m']
    assert nano['platform']=='espressif32 @ 6.13.0' and nano['board']=='waveshare_esp32_s3_nano'
    assert nano['framework']=='arduino' and nano['upload_protocol']=='esptool' and nano['monitor_speed']=='115200'
    assert set(nano['build_flags'].split())=={'-DSMART_HOME_TARGET_NANO','-Wl,--wrap=nvs_flash_init'} and not any(k.startswith('board_') for k in nano)
    assert nano['lib_deps']=='bblanchon/ArduinoJson@6.21.5'
    manifest=json.loads((ROOT/'boards/waveshare_esp32_s3_nano.json').read_text(encoding='utf-8'))
    assert manifest_valid(manifest)
    print('PASS: intended Nano profile pins platform, memory, USB, native variant and esptool')
    for group,key,value in [('upload','flash_size','8MB'),('upload','protocol','dfu'),
                            ('build','variant','arduino_nano_nora'),('build','flash_mode','opi'),
                            ('build','f_flash','120000000L')]:
        bad=copy.deepcopy(manifest);bad[group][key]=value
        assert not manifest_valid(bad)
    for key,value in [('memory_type','qio_qspi'),('partitions','app3M_fat9M_fact512k_16MB.csv')]:
        bad=copy.deepcopy(manifest);bad['build']['arduino'][key]=value;assert not manifest_valid(bad)
    print('PASS: invalid capacities, factory recovery, memory modes, variant and clock are rejected')
    assert not list((ROOT/'variants/waveshare_esp32_s3_nano').glob('*.cpp'))
    for filename,names in {
        'e2_config.h':['kHardwareIoEnabled'],
        'm2_hardware_config.h':['kSensorReadingsEnabled','kRelayHardwareEnabled','kStripHardwareEnabled'],
        'm6_hardware_config.h':['kBh1750HardwareEnabled','kLimitHardwareEnabled','kMotorHardwareEnabled'],
    }.items():
        text=(ROOT/'include'/filename).read_text(encoding='utf-8')
        for name in names:assert re.search(r'constexpr\s+bool\s+'+name+r'\s*=\s*false\s*;',text),name
    print('PASS: all seven hardware gates remain false; variant has no startup constructor')
    folder=ROOT/'.pio/build/waveshare_nano_m'
    for name in ('firmware.bin','bootloader.bin'):
        header=(folder/name).read_bytes()[:4]
        # Arduino's QIO SDK bootstraps with a DIO image header; QIO is enabled
        # by the selected SDK/bootloader. Size/frequency are image evidence.
        assert header[0]==0xe9 and header[2] in (0,2) and header[3]==0x4f,(name,header.hex())
    print('PASS: actual application and bootloader headers declare 16MB and 80MHz')
    partitions=[]
    data=(folder/'partitions.bin').read_bytes()
    for offset in range(0,len(data)-31,32):
        magic,kind,subtype,start,size,label,flags=struct.unpack_from('<HBBII16sI',data,offset)
        if magic!=0x50aa:break
        name=label.split(b'\0')[0].decode('ascii');partitions.append((name,kind,subtype,start,size))
        assert start+size<=16*1024*1024
    ordered=sorted(partitions,key=lambda p:p[3])
    assert all(a[3]+a[4]<=b[3] for a,b in zip(ordered,ordered[1:]))
    assert ('nvs',1,2,0x9000,0x5000) in partitions
    assert ('app0',0,16,0x10000,0x640000) in partitions and ('app1',0,17,0x650000,0x640000) in partitions
    assert not any(p[1:3]==(0,0) for p in partitions)
    print('PASS: actual partition binary fits 16MB, preserves NVS and has no factory-recovery application')
    package=ToolPackageManager().get_package('toolchain-xtensa-esp32s3')
    assert package, 'Install the pinned Nano platform toolchain first'
    objdump=Path(package.path)/'bin/xtensa-esp32s3-elf-objdump'
    if not objdump.is_file():objdump=objdump.with_suffix('.exe')
    disassembly=subprocess.run([str(objdump),'-d','--disassemble=initArduino',str(folder/'firmware.elf')],
                               capture_output=True,text=True,check=True).stdout
    assert '__wrap_nvs_flash_init' in disassembly
    print('PASS: actual Arduino startup calls the no-autoformat NVS guard')
    compiler_probes()
    print('PASS: Nano board contract verified without any device access.')


if __name__=='__main__':main()
