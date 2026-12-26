PCLink network requests
=======================

One TCP connection for the C64, carried in PCLink requests. As with all of
PCLink the C64 asks and the server answers; the server never sends unasked.

Request
-------

| Bytes  | Meaning                                                       |
| ------ | ------------------------------------------------------------- |
| 1      | $d8                                                           |
| 1      | Request: 0 hello, 1 open, 2 close, 3 exchange                 |
| 1      | Sequence number, see below. 0 if not used                     |
| 1      | Most data bytes accepted in the reply, 0-255                  |
| 1      | Number of data bytes, 0-255                                   |
| 0-255  | Data                                                          |
| 1      | CRC of all the above, same as for the other PCLink requests   |
| 1      | $5a                                                           |

Reply
-----

| Bytes  | Meaning                                                       |
| ------ | ------------------------------------------------------------- |
| 1      | $80 + connection state                                        |
| 1      | Data bytes taken from the request, may be less than was sent  |
| 1      | Number of data bytes                                          |
| 0-255  | Data                                                          |
| 1      | CRC of all the above                                          |
| 1      | $5a                                                           |

Connection state: 0 closed, 1 connected, 2 connecting, 3 destination not
allowed, 4 could not connect.

Requests
--------

* Hello: the data in the reply is the protocol version, 1. A server without
  network support does not answer at all, so use a timeout.
* Open: the data is "host:port" in ASCII or PETSCII, upper or lower case. The
  port defaults to 6400. An already open connection is closed. The answer comes
  at once, usually with state 2. Repeat empty exchanges until it changes, which
  takes 10 seconds at most.
* Close: close the connection.
* Exchange: send and receive data. Bytes not taken must be sent again. When the
  other side closes, state 0 is only reported after all data was delivered.

Lost replies
------------

If the reply doesn't arrive or is damaged, the C64 can't know if the data was
taken. So it repeats the exchange with the same sequence number, and the server
repeats its reply without sending or receiving anything. Use a different number
from 1 to 255 for each new exchange. Opening and closing forgets the last one.

The server drops an incomplete request after about a second of silence. Wait at
least that long before repeating.
