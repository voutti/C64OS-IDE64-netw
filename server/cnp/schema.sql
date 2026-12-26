-- Tables used by cnp.server.js 1.5 (from its README).
CREATE TABLE IF NOT EXISTS users (
  userid int NOT NULL AUTO_INCREMENT PRIMARY KEY,
  name varchar(128),
  email varchar(128),
  address varchar(255),
  country varchar(128),
  country_code varchar(128),
  timezone varchar(128),
  cnpusername varchar(16) UNIQUE,
  cnppwordsalt varchar(128),
  cnppwordhash varchar(128)
) DEFAULT CHARSET=utf8mb3;

CREATE TABLE IF NOT EXISTS cnphistory (
  cnphistoryid int NOT NULL AUTO_INCREMENT PRIMARY KEY,
  userid int,
  eventdate datetime,
  eventtype int,
  ipaddress varchar(128)
) DEFAULT CHARSET=utf8mb3;
