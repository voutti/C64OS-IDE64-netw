# CNP server by OpCoders Inc. (MIT), fetched at a fixed revision.
FROM node:22-alpine
ARG CNP_REV=3250c4f
WORKDIR /app
RUN apk add --no-cache --virtual .git git \
 && git clone -q https://github.com/OpCoders-Inc/network-proxy-cnp-server . \
 && git checkout -q "$CNP_REV" && rm -rf .git && apk del .git
COPY package.json ./
RUN npm install --ignore-scripts --omit=dev --no-fund --no-audit
USER node
# The two flags keep the connect behaviour of Node 16, which the server was
# written for. Without them a failed IPv6 attempt is reported to the C64 as a
# failed connection even when IPv4 then succeeds.
CMD ["node", "--dns-result-order=ipv4first", "--no-network-family-autoselection", "cnp.server.js"]
