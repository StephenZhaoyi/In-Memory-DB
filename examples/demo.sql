CREATE TABLE people (name str, age int);
INSERT INTO people (name, age) VALUES ("alice", 30), ("bob", 25), ("carol", 25);
SELECT * FROM people;
SELECT name FROM people WHERE age = 25;
UPDATE people SET name = "Bobby" WHERE name = "bob";
SELECT name, age FROM people WHERE name != "alice";
DELETE FROM people WHERE age = 25;
SELECT * FROM people;

