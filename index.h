// index.h - Mobile-responsive dashboard template
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>ESP32 Time Tracker Dashboard</title>
    <style>
        :root {
            --primary: #2563eb;
            --success: #16a34a;
            --danger: #dc2626;
            --bg: #f8fafc;
            --card-bg: #ffffff;
        }
        body { font-family: 'Segoe UI', system-ui, sans-serif; background-color: var(--bg); margin: 0; padding: 20px; color: #1e293b; }
        .container { max-width: 800px; margin: 0 auto; }
        .card { background: var(--card-bg); padding: 25px; border-radius: 12px; box-shadow: 0 4px 6px -1px rgba(0,0,0,0.1); margin-bottom: 20px; }
        .status-header { display: flex; justify-content: space-between; align-items: center; }
        .status-badge { padding: 8px 16px; border-radius: 20px; font-weight: bold; color: white; transition: background 0.3s ease; }
        .present { background-color: var(--success); }
        .absent { background-color: var(--danger); }
        table { width: 100%; border-collapse: collapse; margin-top: 15px; }
        th { background: #f1f5f9; text-align: left; padding: 12px; font-size: 0.9em; color: #475569; }
        td { border-top: 1px solid #e2e8f0; padding: 12px; font-size: 0.9em; }
        .form-group { display: grid; grid-template-columns: 1fr 1fr auto; gap: 10px; margin-top: 15px; }
        input { padding: 10px; border: 1px solid #cbd5e1; border-radius: 6px; font-size: 0.9em; }
        button { padding: 10px 20px; background: var(--primary); color: white; border: none; border-radius: 6px; cursor: pointer; font-weight: 600; }
        button:hover { background: #1d4ed8; }
        @media (max-width: 600px) { .form-group { grid-template-columns: 1fr; } }
    </style>
</head>
<body>
    <div class="container">
        <div class="card">
            <div class="status-header">
                <h2>Presence Monitor</h2>
                <div id="status-badge" class="status-badge absent">OFFLINE</div>
            </div>
            <p>Your attendance logs are tracked dynamically via BLE proximity.</p>
        </div>

        <div class="card">
            <h3>Manual Correction</h3>
            <form action="/manual" method="POST" class="form-group">
                <input type="datetime-local" name="check_in" required title="Check-in time">
                <input type="datetime-local" name="check_out" title="Check-out time">
                <button type="submit">Update Record</button>
            </form>
        </div>

        <div class="card">
            <h3>Attendance History</h3>
            <table id="logs-table">
                <thead>
                    <tr><th>ID</th><th>Check In</th><th>Check Out</th><th>Status</th></tr>
                </thead>
                <tbody id="logs-body">
                    <!-- Dynamically populated -->
                </tbody>
            </table>
        </div>
    </div>
    <script>
        function updateDashboard() {
            fetch('/status').then(r => r.json()).then(data => {
                const badge = document.getElementById('status-badge');
                badge.innerText = data.state;
                badge.className = 'status-badge ' + (data.state === 'PRESENT' ? 'present' : 'absent');
                const tbody = document.getElementById('logs-body');
                tbody.innerHTML = data.logs.map(log => 
                    `<tr>
                        <td>${log.id}</td>
                        <td>${log.check_in ? log.check_in.replace('T', ' ').substring(0, 16) : '-'}</td>
                        <td>${log.check_out ? log.check_out.replace('T', ' ').substring(0, 16) : 'Active'}</td>
                        <td><b>${log.status}</b></td>
                     </tr>`
                ).join('');
            }).catch(err => console.error("Error updating dashboard:", err));
        }
        setInterval(updateDashboard, 4000);
        updateDashboard();
    </script>
</body>
</html>
)rawliteral";