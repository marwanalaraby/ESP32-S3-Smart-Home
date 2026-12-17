"""Verify actual linked production transports and default-denied contracts; no ports."""
import argparse
from pathlib import Path
import re
import subprocess
from platformio.package.manager.tool import ToolPackageManager
from run_host_tests import find_compiler

ROOT=Path(__file__).resolve().parents[1]
def binary(name):
    package=ToolPackageManager().get_package('toolchain-xtensa-esp32s3')
    if not package:raise RuntimeError('Build the pinned Nano platform first')
    p=Path(package.path)/'bin'/('xtensa-esp32s3-elf-'+name)
    return p if p.is_file() else p.with_suffix('.exe')
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--environment',default='waveshare_driver_compile')
    args=parser.parse_args()
    elf=ROOT/'.pio/build'/args.environment/'firmware.elf'
    symbols=subprocess.check_output([str(binary('nm')),'-C',str(elf)],text=True)
    required=['hardware::RelayDriver::begin','hardware::RelayDriver::apply','hardware::RgbDriver::poll',
              'hardware::MotorDriver::apply','hardware::encodeFrame','hardware::encodePulses',
              'hardware::EspRmt::worker','hardware::EspI2c::worker','hardware::EspGpio::orderedMask',
              'rmt_write_items','i2c_master_cmd_begin']
    if args.environment=='waveshare_driver_compile':required+=['smart_home_driver_compile_probe']
    for symbol in required:
        assert symbol in symbols,('actual linked implementation missing',symbol)
        print('PASS linked production symbol:',symbol)
    # Actual RMT object (including ISR-referenced items) must occupy internal DRAM.
    address=re.search(r'^([0-9a-f]+)\s+[bBdD]\s+hardware::productionRmt\(\)::value$',symbols,re.M)
    assert address and 0x3fc80000<=int(address.group(1),16)<0x3fd00000,'RMT object is not internal DRAM'
    print('PASS RMT buffers live in internal DRAM at',address.group(1))
    compiler=find_compiler();out=ROOT/'.pio/host-tests/activation-contract';out.mkdir(parents=True,exist_ok=True)
    cases=[('default-denied','false,hardware::Board::Unknown,1,0',True),
           ('wrong-board','true,hardware::Board::Unknown,1,7',False),
           ('missing-record','true,hardware::Board::NanoM,1,0',False),
           ('wrong-schema','true,hardware::Board::NanoM,2,7',False)]
    for name,params,success in cases:
        file=out/(name+'.cpp');file.write_text('#include "src/hardware/qualification.h"\nstatic_assert(sizeof(hardware::ActivationContract<'+params+'>)>0,"contract");\n',encoding='utf-8')
        cmd=[compiler.path,'/nologo','/std:c++14','/c','/I'+str(ROOT),str(file),'/Fo'+str(out/(name+'.obj'))] if compiler.is_msvc else [compiler.path,'-std=c++11','-c','-I'+str(ROOT),str(file),'-o',str(out/(name+'.o'))]
        r=subprocess.run(cmd,cwd=out,env=compiler.environment,capture_output=True,text=True)
        assert (r.returncode==0)==success,(name,r.stdout,r.stderr)
        print('PASS activation compile probe:',name)
    print('PASS actual production code linked with default-disabled activation; no hardware execution')
if __name__=='__main__':main()
