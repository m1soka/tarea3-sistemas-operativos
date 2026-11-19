#!/bin/sh
set -eu

simulator=${2:-./simulador}
case ${1:-} in
    contigua)
        set -- 1 32 1 8 48 1
        ;;
    enlazada)
        set -- 1 16 2 16 64 7
        ;;
    indexada)
        set -- 1 16 3 8 48 1
        ;;
    fragmentacion)
        set -- 1 32 1 8 55 7
        ;;
    *)
        echo "Uso: $0 {contigua|enlazada|indexada|fragmentacion} [ruta-al-simulador]" >&2
        exit 2
        ;;
esac

printf '%s\n' "$1" "$2" "$3" "$4" "$5" | "$simulator" --seed "$6"
