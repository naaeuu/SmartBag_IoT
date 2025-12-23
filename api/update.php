<?php
header("Content-Type: application/json");
include '../db/connect.php';

$data = json_decode(file_get_contents('php://input'), true);
if (!$data) {
    echo json_encode(["error" => "Invalid JSON"]);
    exit;
}

$stmt = $pdo->prepare("
    INSERT INTO sensor_data (ax, ay, az, items, mode, ditinggal, alarm, created_at) 
    VALUES (?, ?, ?, ?, ?, ?, ?, NOW())
");
$stmt->execute([
    $data['ax'] ?? 0,
    $data['ay'] ?? 0,
    $data['az'] ?? 0,
    $data['items'] ?? 0,
    $data['mode'] ?? 'AMAN',
    $data['ditinggal'] ?? 0,
    $data['alarm'] ?? 0
]);

echo json_encode(["status" => "success"]);
?>