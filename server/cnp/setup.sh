#!/bin/sh
# Build and start the CNP server on port 6400 and create the first login.
# Run again after changing the Dockerfile; users are kept.
#   ./setup.sh [username]
# Remove everything: docker rm -f cnp-server cnp-db; docker volume rm cnp-db
#                    (the last one deletes the users)
# Secrets stay outside the project, in ~/.config/cnp-server.
set -e
cd "$(dirname "$0")"
C="$HOME/.config/cnp-server"
mkdir -p "$C"; chmod 700 "$C"
umask 077
if [ ! -f "$C/db.env" ]; then
	P=$(od -An -N16 -tx1 /dev/urandom | tr -d ' \n')
	cat > "$C/db.env" <<-X
	MARIADB_DATABASE=cnp
	MARIADB_USER=cnp
	MARIADB_PASSWORD=$P
	MARIADB_RANDOM_ROOT_PASSWORD=1
	X
	echo "NODE_CONFIG={\"cnp_server_mysql\":{\"host\":\"127.0.0.1\",\"user\":\"cnp\",\"password\":\"$P\",\"database\":\"cnp\"}}" > "$C/server.env"
fi

docker build -q --network host -t cnp-server .
if ! docker container inspect cnp-db >/dev/null 2>&1; then
	docker run -d --name cnp-db --restart unless-stopped -p 127.0.0.1:3306:3306 \
		--env-file "$C/db.env" -v cnp-db:/var/lib/mysql \
		mariadb:11.4 >/dev/null
fi
docker start cnp-db >/dev/null
i=0
until docker exec cnp-db healthcheck.sh --connect --innodb_initialized >/dev/null 2>&1; do
	i=$((i+1)); [ $i -lt 90 ] || { echo "database did not start" >&2; exit 1; }
	sleep 1
done
docker exec -i cnp-db sh -c 'mariadb -ucnp -p"$MARIADB_PASSWORD" cnp' < schema.sql

docker rm -f cnp-server >/dev/null 2>&1 || true
# Uses the PC's own network, so its firewall (ufw) decides who reaches port 6400.
docker run -d --name cnp-server --init --restart unless-stopped \
	--network host --env-file "$C/server.env" cnp-server >/dev/null

if [ ! -f "$C/login" ]; then
	U="${1:-timo}"
	# Digits only: no upper/lower case doubts between PETSCII and ASCII.
	P=$(od -An -N12 -tu4 /dev/urandom | tr -d ' \n' | cut -c1-12)
	./user.sh "$U" "$P"
	printf 'username: %s\npassword: %s\n' "$U" "$P" > "$C/login"
fi
echo "CNP server started. Login details are in $C/login"
