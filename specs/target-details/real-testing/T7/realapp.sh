#!/bin/sh
/tmp/realtest-T7/driver/build/ac/AgenticCMake/src/app/AgenticCMake &
pid=$!
sleep 4
import -window root "$1/realapp_startup.png"
kill $pid
