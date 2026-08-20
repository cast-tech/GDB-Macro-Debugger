set -e

Red='\033[0;31m'          # Red
Green='\033[0;32m'        # Green
Bold='\033[1m'

DIR=$(dirname "$(readlink -f "$0")")
TOTAL_CPU=$(nproc --all)
CPU=$((TOTAL_CPU / 4))
LIT_PATH=$(which lit)

if [ "$CPU" -eq 0 ];
then
  export CPU=1
fi

fail=0

echo
echo -e "${Green}${Bold}*** Tests ***${Bold}${Green}"
echo
cd "$DIR"
python3 "$LIT_PATH" -v --time-tests -j $CPU . 
cd -

exit $fail
