<?php
header("Content-Type: application/json");
include '../db/connect.php';

$stmt = $pdo->query("SELECT * FROM sensor_data ORDER BY id DESC LIMIT 1");
$row = $stmt->fetch();

if ($row) {
    echo json_encode($row);
} else {
    echo json_encode([
        "ax" => 0, "ay" => 0, "az" => 0, "items" => 0,
        "mode" => "AMAN", "ditinggal" => 0, "alarm" => 0
    ]);
}
?>