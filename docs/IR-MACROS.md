# IR Macro Sequencer

Save IR captures with **More → IR Remote → Record**, or import supported raw
Flipper signals. Create `/ir/macro.txt` on the SD card. Each line is a saved
profile filename followed by a delay in milliseconds **after** that transmission:

```text
# Name is the file, not the capture's display label
ir_0000.bin 1000
ir_import_0000.bin 500
ir_0001.bin 0
```

Then choose **IR Remote → Macro Sequencer**. The tool validates all listed
files before starting; release the button used to open the screen, then press
Select to transmit. Left exits or cancels between signals. A signal already
being transmitted is blocking and cannot be interrupted until it finishes.
The last delay is not used. Up to 16 steps and delays from 0 to 60000 ms are
accepted. Only `ir_*.bin` base filenames inside `/ir` are accepted; no paths.

The file is edited externally, not on the device. Repeat this only for equipment
you are authorized to control. This feature and the actual IR timing have not
yet been validated on the target hardware.
