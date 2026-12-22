"""One-shot DS3231 sync for the original USBtinyISP / ATmega2560 V2.1 board."""
import argparse
import datetime as dt
from pathlib import Path
import secrets
import socket
import statistics
import struct
import subprocess
import tempfile
import time

ZONE = dt.timezone(dt.timedelta(hours=8))
# External reset startup estimate for this 16 MHz board, including USB release.
STARTUP = 0.067


def crc(data):
    value = 0
    for byte in data:
        value ^= byte
        for _ in range(8):
            value = ((value << 1) ^ (7 if value & 128 else 0)) & 255
    return value


def reference():
    samples = []
    for host in ('ntp.aliyun.com', 'ntp.tencent.com', 'time.apple.com'):
        try:
            with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
                sock.settimeout(1.5)
                sock.connect((host, 123))
                t0 = time.time()
                sent = struct.pack('!Q', int((t0 + 2208988800) * (1 << 32)))
                sock.send(b'\x23' + bytes(39) + sent)
                data = sock.recv(1024)
                t1 = time.time()
            if (len(data) < 48 or data[24:32] != sent or data[0] >> 6 == 3
                    or data[0] & 7 != 4 or not 1 <= data[1] <= 15 or t1-t0 > .25):
                continue
            a, b = [x/(1 << 32)-2208988800 for x in struct.unpack('!QQ',data[32:48])]
            offset = ((a-t0)+(b-t1))/2
            print(f'{host} UTC offset vs host {offset:+.4f}s, RTT {t1-t0:.4f}s')
            samples.append(offset)
        except OSError as error:
            print(host, error)
    if len(samples) < 2 or max(samples)-min(samples) > .1 or abs(statistics.median(samples)) > 2:
        raise RuntimeError('NTP consensus unavailable')
    return statistics.median(samples)


def exchange(avr, offset, set_time):
    # -t keeps RESET asserted after AVRDUDE has verified the EEPROM packet.
    # Align release with an absolute second and measure the command latency.
    target = int(time.time()+offset)+4
    expected = dt.datetime.fromtimestamp(target, ZONE)
    when = target - offset - STARTUP + (-.250 if set_time else .330)
    request = bytes([167,50,1 if set_time else 2,secrets.randbelow(255),
                     expected.year-2000,expected.month,expected.day,
                     expected.hour,expected.minute,expected.second])
    packet = request + bytes([crc(request)])
    with tempfile.TemporaryDirectory() as tmp:
        file = Path(tmp)/'command.bin'
        file.write_bytes(packet)
        with subprocess.Popen(avr+['-U',f'eeprom:w:{file}:r','-t'],
                              stdin=subprocess.PIPE,stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT) as proc:
            while proc.poll() is None:
                left = when - time.time()
                if left <= 0:
                    break
                time.sleep(min(left, .025))
            start = time.time()
            output, _ = proc.communicate(b'quit\n',timeout=8)
            elapsed = time.time()-start
            if proc.returncode or b'11 bytes of eeprom verified' not in output:
                raise RuntimeError(output.decode(errors='replace'))
        print('SET' if set_time else 'CHECK',expected.isoformat(),
              f'release jitter {start-when:+.4f}s, exit {elapsed:.4f}s')
        time.sleep(2)
        reply = Path(tmp)/'reply.bin'
        subprocess.run(avr+['-n','-U',f'eeprom:r:{reply}:r'],check=True,capture_output=True)
        image = reply.read_bytes()
        r = image[16:31]
        if (image[0] != 0 or len(r) != 15 or crc(r[:14]) != r[14]
                or r[:4] != bytes([81,request[3],request[2],1]) or r[11]):
            raise RuntimeError('Invalid or stale RTC acknowledgement '+r.hex())
        edge = dt.datetime(2000+r[4],*r[5:10],tzinfo=ZONE)
        if r[10] != edge.isoweekday():
            raise RuntimeError('weekday mismatch')
        ms = int.from_bytes(r[12:14],'little')
        delta = edge.timestamp()-(start+offset+STARTUP+ms/1000)
        print('RTC second edge',edge.isoformat(),'weekday',r[10], 'OSF',r[11],
              'at boot ms',ms,f'RTC minus NTP estimate {delta:+.4f}s, raw {r.hex()}')
        if elapsed>.1 or abs(start-when)>.1 or abs(delta)>.25:
            raise RuntimeError('Timing uncertainty or clock offset too high')
        return delta


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--avrdude', default='avrdude')
    parser.add_argument('--config')
    parser.add_argument('--hex', type=Path, required=True)
    parser.add_argument('--set', action='store_true',help='set Beijing time before checking')
    args = parser.parse_args()
    command = [args.avrdude,'-N','-D','-p','m2560','-c','usbtiny','-P','usb','-B','4']
    if args.config:
        command += ['-C',args.config]
    if not args.hex.is_file():
        parser.error('missing V2.1 HEX')
    correction = reference()
    subprocess.run(command+['-n','-U',f'flash:v:{args.hex}:i'], check=True)
    if args.set:
        exchange(command,correction,True)
    exchange(command,correction,False)
