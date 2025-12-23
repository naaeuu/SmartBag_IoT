CREATE DATABASE smartbag;
USE smartbag;

CREATE TABLE sensor_data (
    id INT AUTO_INCREMENT PRIMARY KEY,
    ax FLOAT,
    ay FLOAT,
    az FLOAT,
    items INT,
    mode VARCHAR(20),
    ditinggal TINYINT(1),
    alarm TINYINT(1),
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);