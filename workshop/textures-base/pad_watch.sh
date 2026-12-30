#!/bin/bash
# 15 минут ждёт геймпад, пишет трафик и причину каждого обрыва. Устройства не удаляет и не сопрягает.
S=$1; P=/org/bluez/hci0/dev_0C_35_26_56_A0_22
sudo -n timeout 900 btmon -T -w "$S/watch.snoop" >/dev/null 2>&1 &
python3 ai_textures/pad_check.py 900 &
end=$((SECONDS+895))
while [ $SECONDS -lt $end ]; do
  busctl get-property org.bluez $P org.bluez.Device1 Connected 2>/dev/null | grep -q true || timeout 10 busctl call org.bluez $P org.bluez.Device1 Connect >/dev/null 2>&1
  sleep 3
done
wait
echo "== обрывы"; sudo -n btmon -T -r "$S/watch.snoop" 2>/dev/null | grep -A4 -E 'Disconnec.*\(0x05\)' | grep -E '^>|Reason|Address' | cut -c1-120
