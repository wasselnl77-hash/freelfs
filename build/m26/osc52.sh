#!/bin/sh
# sets the terminal's clipboard to "pasted-text" (OSC 52): the tests paste it into the TUIs
printf '\033]52;c;cGFzdGVkLXRleHQ=\a'
