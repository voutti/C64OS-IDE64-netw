#!/bin/sh
# Add a CNP user or change the password: ./user.sh name password
set -e
cd "$(dirname "$0")"
case "$1$2" in *[!A-Za-z0-9]*|"") echo "use letters and digits only" >&2; exit 1;; esac
[ -n "$2" ] && [ ${#1} -le 16 ] && [ ${#2} -le 16 ] || { echo "usage: ./user.sh name password (max 16 characters each)" >&2; exit 1; }
S=$(od -An -N8 -tx1 /dev/urandom | tr -d ' \n')
H=$(printf %s "$S$2" | md5sum | cut -d' ' -f1)
echo "INSERT INTO users (name,cnpusername,cnppwordsalt,cnppwordhash) VALUES ('$1','$1','$S','$H')
 ON DUPLICATE KEY UPDATE cnppwordsalt='$S', cnppwordhash='$H';" |
docker exec -i cnp-db sh -c 'mariadb -ucnp -p"$MARIADB_PASSWORD" cnp'
echo "user $1 saved"
