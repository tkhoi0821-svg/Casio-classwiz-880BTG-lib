#!/bin/sh
# Build the host test binaries (needs g++) and run every test (python3 + Pillow + numpy; ffmpeg enables the video tests, OpenCV the QR decode tests).
cd "$(dirname "$0")" || exit 1
S=../../src
# SAN=1 ./build.sh  builds everything with AddressSanitizer + UndefinedBehaviorSanitizer
if [ -n "$SAN" ]; then OPT="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined"; else OPT="-O2"; fi
CXX="g++ -std=c++17 $OPT -I. -I$S"
ALL="$S/CasioST75256.cpp"
WRAITH="$S/WraithUI.cpp $S/WraithWidgets.cpp $S/WraithText.cpp $S/WraithExtra.cpp $S/WraithSys.cpp $S/WraithTelex.cpp"
$CXX -o jpgdec jpgdec.cpp $S/CasioJpeg.cpp || exit 1
$CXX -o split split.cpp $S/CasioMjpeg.cpp $S/CasioJpeg.cpp $ALL || exit 1
$CXX -o player player.cpp $S/CasioMjpeg.cpp $S/CasioJpeg.cpp $ALL || exit 1
$CXX -o mjpegplay mjpegplay.cpp $S/CasioMjpeg.cpp $S/CasioJpeg.cpp $ALL || exit 1
$CXX -o c2vplay c2vplay.cpp $S/CasioC2v.cpp $ALL || exit 1
$CXX -o core_test core_test.cpp $ALL || exit 1
$CXX -o unicode_test unicode_test.cpp $ALL || exit 1
$CXX -o wraith_test wraith_test.cpp $WRAITH $ALL || exit 1
$CXX -o extra_test extra_test.cpp $WRAITH $S/CasioConsole.cpp $ALL || exit 1
$CXX -o wraith2_test wraith2_test.cpp $WRAITH $ALL || exit 1
$CXX -o wraith3_test wraith3_test.cpp $WRAITH $ALL || exit 1
$CXX -o wraith4_test wraith4_test.cpp $WRAITH $ALL || exit 1
$CXX -o telex_test telex_test.cpp $S/WraithTelex.cpp || exit 1
$CXX -o wcalc_test wcalc_test.cpp $S/WraithMath.cpp $S/CasioMath.cpp $S/CasioCalc.cpp $WRAITH $ALL || exit 1
$CXX -o math_test math_test.cpp $S/CasioMath.cpp $ALL || exit 1
$CXX -o calc_test calc_test.cpp $S/CasioCalc.cpp $S/CasioMath.cpp $ALL || exit 1
$CXX -o buttonmatrix_test buttonmatrix_test.cpp $WRAITH $ALL || exit 1
g++ -std=gnu++2b $OPT -pthread -I../idf_mock -I../../idf/compat -I$S -o idf_shim_test ../idf_shim_test.cpp ../idf_mock/idf_mock.cpp ../../idf/compat/casio_idf_compat.cpp $WRAITH $S/CasioST75256.cpp || exit 1
$CXX -o font15_test font15_test.cpp $ALL || exit 1
$CXX -o symbols_test symbols_test.cpp $ALL || exit 1
$CXX -o pngtool pngtool.cpp $S/CasioPng.cpp $S/CasioJpeg.cpp $ALL || exit 1      # used by run_tests5.py
$CXX -o wraith5_test wraith5_test.cpp $WRAITH $ALL || exit 1
# 1.6.0: lite profile, then full profile with the std::thread display task, then the hardware JPEG glue against its mock
$CXX -pthread -o v160_test v160_test.cpp $S/CasioJpeg.cpp $S/CasioMjpeg.cpp $ALL || exit 1
g++ -std=c++17 $OPT -I. -I$S -pthread -DCASIO_PROFILE_FULL -DCASIO_HOST_ASYNC -o v160_full_test v160_test.cpp $S/CasioJpeg.cpp $S/CasioMjpeg.cpp $ALL || exit 1
g++ -std=c++17 $OPT -I. -I../idf_mock -I$S -DCASIO_PROFILE_FULL -o hwjpeg_test hwjpeg_test.cpp $S/CasioJpeg.cpp || exit 1
$CXX -o qr_test qr_test.cpp $S/CasioQR.cpp $ALL || exit 1
$CXX -o qrdump qrdump.cpp $S/CasioQR.cpp $ALL || exit 1
$CXX -o qrwifi qrwifi.cpp $S/CasioQR.cpp $ALL || exit 1
./core_test && ./unicode_test | tail -1 && ./wraith_test && ./wraith2_test && ./wraith3_test && ./wraith4_test && ./telex_test && ./math_test && ./calc_test && ./wcalc_test && ./buttonmatrix_test && ./idf_shim_test && ./extra_test && ./font15_test && ./qr_test && ./symbols_test && ./wraith5_test && ./v160_test && ./v160_full_test && ./hwjpeg_test || exit 1
python3 run_tests.py && python3 run_tests2.py && python3 run_tests3.py && python3 run_tests4.py && python3 run_tests5.py && python3 smoke.py
