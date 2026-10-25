#!/bin/zsh
cd -- "${0:A:h}" || exit 1
/usr/bin/python3 check_cache.py
status_code=$?
echo "\n按回车关闭窗口"
read -r
exit "$status_code"
