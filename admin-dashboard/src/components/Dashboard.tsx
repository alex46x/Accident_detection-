"use client";

import dynamic from "next/dynamic";
import { useEffect, useState } from "react";
import { signOut, type User } from "firebase/auth";
import { off, onValue, ref, set, update } from "firebase/database";
import { collection, doc, limit, onSnapshot, orderBy, query, updateDoc } from "firebase/firestore";
import { httpsCallable } from "firebase/functions";
import {
  Activity,
  AlertTriangle,
  Battery,
  LogOut,
  MapPin,
  Radio,
  Settings,
  ShieldAlert,
  Terminal,
} from "lucide-react";
import { auth, firestore, functionsClient, rtdb } from "@/lib/firebase";
import type { AccidentRecord, AuditLogRecord, DeviceConfig, DeviceTelemetry } from "@/lib/types";
import { Sparkline } from "./Sparkline";

const LiveMap = dynamic(() => import("./LiveMap"), { ssr: false });

const DEVICE_ID = "VEHICLE_001";
const PHONE_REGEX = /^\+[1-9]\d{7,14}$/;

type TabKey = "overview" | "tracking" | "accidents" | "config" | "diagnostics" | "audit";

const DEFAULT_CONFIG: DeviceConfig = {
  detectionEnabled: true,
  maintenanceMode: false,
  buzzerEnabled: true,
  smsEnabled: true,
  callEnabled: true,
  confirmationDuration: 15000,
  impactThreshold: 4.0,
  telemetryInterval: 3000,
  emergencyContact: "+8801700000000",
  version: 1,
  contacts: [{ name: "Primary Contact", phone: "+8801700000000", priority: 1 }],
};

export function Dashboard({ user }: { user: User }) {
  const [tab, setTab] = useState<TabKey>("overview");
  const [telemetry, setTelemetry] = useState<DeviceTelemetry>({});
  const [config, setConfig] = useState<DeviceConfig>(DEFAULT_CONFIG);
  const [accidents, setAccidents] = useState<AccidentRecord[]>([]);
  const [auditLogs, setAuditLogs] = useState<AuditLogRecord[]>([]);
  const [route, setRoute] = useState<Array<[number, number]>>([]);
  const [accelHist, setAccelHist] = useState<number[]>([]);
  const [gyroHist, setGyroHist] = useState<number[]>([]);
  const [hrHist, setHrHist] = useState<number[]>([]);
  const [mq3Hist, setMq3Hist] = useState<number[]>([]);
  const [statusMsg, setStatusMsg] = useState("");
  const [newContactName, setNewContactName] = useState("");
  const [newContactPhone, setNewContactPhone] = useState("");

  useEffect(() => {
    if (!rtdb) return;
    const devRef = ref(rtdb, `devices/${DEVICE_ID}`);
    const cfgRef = ref(rtdb, `configurations/${DEVICE_ID}`);

    onValue(devRef, (snap) => {
      const val = (snap.val() as DeviceTelemetry | null) ?? {};
      setTelemetry(val);
      if (val.gps?.valid) {
        setRoute((prev) => [...prev.slice(-49), [val.gps!.latitude, val.gps!.longitude]]);
      }
      if (val.sensors) {
        const s = val.sensors;
        const aMag = Math.hypot(s.accelX ?? 0, s.accelY ?? 0, s.accelZ ?? 0);
        const gMag = Math.hypot(s.gyroX ?? 0, s.gyroY ?? 0, s.gyroZ ?? 0);
        setAccelHist((p) => [...p.slice(-29), aMag]);
        setGyroHist((p) => [...p.slice(-29), gMag]);
        setHrHist((p) => [...p.slice(-29), s.heartRateValid ? s.heartRateBpm : 0]);
        setMq3Hist((p) => [...p.slice(-29), s.mq3Mv ?? 0]);
      }
    });

    onValue(cfgRef, (snap) => {
      const val = snap.val() as Partial<DeviceConfig> | null;
      if (val) setConfig((prev) => ({ ...prev, ...val }));
    });

    return () => {
      off(devRef);
      off(cfgRef);
    };
  }, []);

  useEffect(() => {
    if (!firestore) return;
    const qAcc = query(collection(firestore, "accidents"), orderBy("timestampMs", "desc"), limit(30));
    const qAud = query(collection(firestore, "auditLogs"), orderBy("timestamp", "desc"), limit(30));

    const unsubAcc = onSnapshot(qAcc, (snap) => {
      setAccidents(snap.docs.map((d) => ({ id: d.id, ...(d.data() as Omit<AccidentRecord, "id">) })));
    });
    const unsubAud = onSnapshot(qAud, (snap) => {
      setAuditLogs(snap.docs.map((d) => ({ id: d.id, ...(d.data() as Omit<AuditLogRecord, "id">) })));
    });

    return () => {
      unsubAcc();
      unsubAud();
    };
  }, []);

  const isOnline = Boolean(telemetry.lastSeen && Date.now() - telemetry.lastSeen < 35000);
  const currentState = telemetry.state ?? "UNKNOWN";
  const isEmergency = currentState === "EMERGENCY" || currentState === "MANUAL_SOS";

  async function saveConfig(next: DeviceConfig) {
    if (!rtdb) return;
    const payload: DeviceConfig = {
      ...next,
      detectionEnabled: next.maintenanceMode ? next.detectionEnabled : true,
      version: (next.version ?? 1) + 1,
    };
    await set(ref(rtdb, `configurations/${DEVICE_ID}`), payload);
    setStatusMsg(`Saved configuration v${payload.version}`);
  }

  async function sendCommand(type: string) {
    if (!rtdb) return;
    const commandId = `CMD-${Date.now()}`;
    await update(ref(rtdb, `commands/${DEVICE_ID}/${commandId}`), {
      commandId,
      type,
      issuedBy: user.email ?? user.uid,
      timestamp: Date.now(),
      expiresAt: Date.now() + 60000,
      status: "PENDING",
    });
    setStatusMsg(`Sent ${type} (${commandId})`);
  }

  async function verifyAccident(eventId: string, status: "ACKNOWLEDGED" | "FALSE_ALARM") {
    try {
      if (functionsClient) {
        const fn = httpsCallable(functionsClient, "acknowledgeAccident");
        await fn({ eventId, status });
        setStatusMsg(`Event ${eventId} marked ${status}`);
        return;
      }
    } catch {
      // Fallback for Firebase Spark (Free) plan without Cloud Functions
    }
    if (!firestore) return;
    try {
      await updateDoc(doc(firestore, "accidents", eventId), {
        verificationStatus: status,
        acknowledgedBy: user.email ?? user.uid,
      });
      setStatusMsg(`Event ${eventId} marked ${status}`);
    } catch (err) {
      setStatusMsg(err instanceof Error ? err.message : "Failed to verify event");
    }
  }

  function addContact(e: React.FormEvent) {
    e.preventDefault();
    if (!PHONE_REGEX.test(newContactPhone.trim())) {
      setStatusMsg("Invalid phone format. Use E.164 (e.g. +8801712345678).");
      return;
    }
    const existing = config.contacts ?? [];
    const nextContacts = [
      ...existing,
      { name: newContactName.trim() || "Contact", phone: newContactPhone.trim(), priority: existing.length + 1 },
    ];
    void saveConfig({
      ...config,
      contacts: nextContacts,
      emergencyContact: nextContacts[0].phone,
    });
    setNewContactName("");
    setNewContactPhone("");
  }

  const tabs: Array<{ key: TabKey; label: string }> = [
    { key: "overview", label: "Overview" },
    { key: "tracking", label: "GPS & Sensors" },
    { key: "accidents", label: "Accidents" },
    { key: "config", label: "Config & Contacts" },
    { key: "diagnostics", label: "Diagnostics" },
    { key: "audit", label: "Audit Logs" },
  ];

  return (
    <div className="min-h-screen bg-[#090d16] text-slate-200">
      <header className="border-b border-slate-800 bg-slate-900/80 px-4 py-3 sm:px-6">
        <div className="mx-auto flex max-w-7xl flex-wrap items-center justify-between gap-3">
          <div className="flex items-center gap-3">
            <ShieldAlert className="h-5 w-5 text-sky-400" />
            <span className="font-semibold tracking-tight text-slate-100">SENTINEL V1.0</span>
            <span className="rounded border border-slate-700 bg-slate-800 px-2 py-0.5 font-mono text-xs text-slate-300">
              {DEVICE_ID}
            </span>
            <span
              className={`rounded px-2 py-0.5 text-xs font-medium ${
                isOnline ? "bg-emerald-500/15 text-emerald-400" : "bg-slate-800 text-slate-400"
              }`}
            >
              {isOnline ? "ONLINE" : "OFFLINE"}
            </span>
            <span
              className={`rounded px-2 py-0.5 text-xs font-medium ${
                isEmergency ? "bg-rose-500/20 text-rose-400" : "bg-sky-500/15 text-sky-300"
              }`}
            >
              {currentState}
            </span>
          </div>
          <div className="flex items-center gap-3 text-xs text-slate-400">
            <span>{user.email}</span>
            <button
              onClick={() => auth && signOut(auth)}
              className="inline-flex items-center gap-1 rounded border border-slate-700 px-2.5 py-1 text-slate-300 hover:bg-slate-800"
            >
              <LogOut className="h-3.5 w-3.5" /> Sign out
            </button>
          </div>
        </div>
      </header>

      <nav className="border-b border-slate-800 bg-slate-900/40 px-4 sm:px-6">
        <div className="mx-auto flex max-w-7xl gap-1 overflow-x-auto py-2">
          {tabs.map((t) => (
            <button
              key={t.key}
              onClick={() => setTab(t.key)}
              className={`whitespace-nowrap rounded-md px-3 py-1.5 text-xs font-medium transition ${
                tab === t.key
                  ? "bg-slate-800 text-sky-400"
                  : "text-slate-400 hover:bg-slate-800/50 hover:text-slate-200"
              }`}
            >
              {t.label}
            </button>
          ))}
        </div>
      </nav>

      <main className="mx-auto max-w-7xl space-y-6 p-4 sm:p-6">
        {statusMsg && (
          <div className="flex items-center justify-between rounded-lg border border-sky-500/30 bg-sky-500/10 px-4 py-2 text-xs text-sky-200">
            <span>{statusMsg}</span>
            <button onClick={() => setStatusMsg("")} className="text-sky-400 hover:underline">
              Dismiss
            </button>
          </div>
        )}

        {telemetry.latestAlert && telemetry.latestAlert.verificationStatus === "UNVERIFIED" && (
          <div className="flex flex-wrap items-center justify-between gap-3 rounded-lg border border-rose-500/40 bg-rose-500/10 p-4">
            <div className="flex items-center gap-3">
              <AlertTriangle className="h-5 w-5 text-rose-400" />
              <div>
                <p className="text-sm font-semibold text-rose-200">
                  Active Alert: {telemetry.latestAlert.eventType} ({telemetry.latestAlert.reason})
                </p>
                <p className="text-xs text-rose-300/80">
                  ID: {telemetry.latestAlert.eventId} · Impact: {telemetry.latestAlert.impact.toFixed(2)} G
                </p>
              </div>
            </div>
            <div className="flex gap-2">
              <button
                onClick={() => verifyAccident(telemetry.latestAlert!.eventId, "ACKNOWLEDGED")}
                className="rounded bg-rose-600 px-3 py-1.5 text-xs font-medium text-white hover:bg-rose-500"
              >
                Acknowledge
              </button>
              <button
                onClick={() => verifyAccident(telemetry.latestAlert!.eventId, "FALSE_ALARM")}
                className="rounded border border-slate-700 bg-slate-900 px-3 py-1.5 text-xs text-slate-300 hover:bg-slate-800"
              >
                False Alarm
              </button>
            </div>
          </div>
        )}

        {tab === "overview" && (
          <div className="grid gap-4 sm:grid-cols-2 lg:grid-cols-4">
            <StatCard
              icon={<MapPin className="h-4 w-4 text-sky-400" />}
              label="GPS Speed"
              value={`${(telemetry.gps?.speedKmh ?? 0).toFixed(1)} km/h`}
              sub={
                telemetry.gps?.valid
                  ? `${telemetry.gps.latitude.toFixed(5)}, ${telemetry.gps.longitude.toFixed(5)}`
                  : "No GPS fix"
              }
            />
            <StatCard
              icon={<Activity className="h-4 w-4 text-emerald-400" />}
              label="Driver Heart Rate"
              value={telemetry.sensors?.heartRateValid ? `${telemetry.sensors.heartRateBpm.toFixed(0)} BPM` : "--"}
              sub={telemetry.sensors?.heartRateValid ? "Signal valid" : "No finger / acquiring"}
            />
            <StatCard
              icon={<Radio className="h-4 w-4 text-amber-400" />}
              label="MQ-3 Alcohol Vapor"
              value={telemetry.sensors?.mq3Warning ? "WARNING" : "NORMAL"}
              sub={`${telemetry.sensors?.mq3Mv ?? 0} mV`}
            />
            <StatCard
              icon={<Battery className="h-4 w-4 text-sky-400" />}
              label="Backup Battery"
              value={`${telemetry.battery?.percent ?? 0}%`}
              sub={`${(telemetry.battery?.voltage ?? 0).toFixed(2)} V${telemetry.battery?.powerLoss ? " · PWR LOSS" : ""}`}
            />
          </div>
        )}

        {tab === "tracking" && (
          <div className="space-y-4">
            <LiveMap
              latitude={telemetry.gps?.latitude ?? 23.8103}
              longitude={telemetry.gps?.longitude ?? 90.4125}
              gpsValid={Boolean(telemetry.gps?.valid)}
              route={route}
            />
            <div className="grid gap-4 sm:grid-cols-2 lg:grid-cols-4">
              <Sparkline values={accelHist} label="Accel Magnitude" unit="m/s²" color="#38bdf8" />
              <Sparkline values={gyroHist} label="Gyro Magnitude" unit="rad/s" color="#a78bfa" />
              <Sparkline values={hrHist} label="Heart Rate" unit="BPM" color="#34d399" />
              <Sparkline values={mq3Hist} label="MQ-3 Sensor" unit="mV" color="#fbbf24" />
            </div>
          </div>
        )}

        {tab === "accidents" && (
          <div className="overflow-x-auto rounded-lg border border-slate-800 bg-slate-900/60">
            <table className="w-full text-left text-xs">
              <thead className="border-b border-slate-800 text-slate-400">
                <tr>
                  <th className="p-3">Event ID</th>
                  <th className="p-3">Type / Reason</th>
                  <th className="p-3">Impact</th>
                  <th className="p-3">GPS</th>
                  <th className="p-3">Verification</th>
                  <th className="p-3">Actions</th>
                </tr>
              </thead>
              <tbody className="divide-y divide-slate-800">
                {accidents.map((ev) => (
                  <tr key={ev.id} className="hover:bg-slate-800/30">
                    <td className="p-3 font-mono">{ev.id}</td>
                    <td className="p-3">
                      {ev.eventType} <span className="text-slate-400">({ev.reason ?? "-"})</span>
                    </td>
                    <td className="p-3 font-mono">{(ev.impact ?? 0).toFixed(2)} G</td>
                    <td className="p-3">
                      {ev.gpsValid ? `${ev.latitude?.toFixed(4)}, ${ev.longitude?.toFixed(4)}` : "Unavailable"}
                    </td>
                    <td className="p-3">{ev.verificationStatus ?? "UNVERIFIED"}</td>
                    <td className="flex gap-2 p-3">
                      <button
                        onClick={() => verifyAccident(ev.id, "ACKNOWLEDGED")}
                        className="rounded bg-sky-600 px-2 py-1 text-white hover:bg-sky-500"
                      >
                        Ack
                      </button>
                      <button
                        onClick={() => verifyAccident(ev.id, "FALSE_ALARM")}
                        className="rounded border border-slate-700 px-2 py-1 text-slate-300 hover:bg-slate-800"
                      >
                        False Alarm
                      </button>
                    </td>
                  </tr>
                ))}
                {accidents.length === 0 && (
                  <tr>
                    <td colSpan={6} className="p-6 text-center text-slate-500">
                      No accident events recorded yet.
                    </td>
                  </tr>
                )}
              </tbody>
            </table>
          </div>
        )}

        {tab === "config" && (
          <div className="grid gap-6 lg:grid-cols-2">
            <div className="space-y-4 rounded-lg border border-slate-800 bg-slate-900/60 p-4">
              <div className="flex items-center gap-2 text-sm font-semibold">
                <Settings className="h-4 w-4 text-sky-400" /> Device Configuration (v{config.version})
              </div>
              <label className="flex items-center justify-between text-xs">
                <span>Maintenance Mode (required to disable detection)</span>
                <input
                  type="checkbox"
                  checked={config.maintenanceMode}
                  onChange={(e) => setConfig({ ...config, maintenanceMode: e.target.checked })}
                />
              </label>
              <label className="flex items-center justify-between text-xs">
                <span>Accident Detection Enabled</span>
                <input
                  type="checkbox"
                  disabled={!config.maintenanceMode}
                  checked={config.detectionEnabled}
                  onChange={(e) => setConfig({ ...config, detectionEnabled: e.target.checked })}
                />
              </label>
              <label className="flex items-center justify-between text-xs">
                <span>Buzzer Enabled</span>
                <input
                  type="checkbox"
                  checked={config.buzzerEnabled}
                  onChange={(e) => setConfig({ ...config, buzzerEnabled: e.target.checked })}
                />
              </label>
              <label className="flex items-center justify-between text-xs">
                <span>Emergency SMS / Voice Call</span>
                <div className="flex gap-3">
                  <input
                    type="checkbox"
                    checked={config.smsEnabled}
                    onChange={(e) => setConfig({ ...config, smsEnabled: e.target.checked })}
                  />
                  <input
                    type="checkbox"
                    checked={config.callEnabled}
                    onChange={(e) => setConfig({ ...config, callEnabled: e.target.checked })}
                  />
                </div>
              </label>
              <div className="grid grid-cols-2 gap-3 text-xs">
                <label className="space-y-1">
                  <span className="text-slate-400">Impact Threshold (G)</span>
                  <input
                    type="number"
                    step="0.5"
                    min="2.5"
                    max="12"
                    value={config.impactThreshold}
                    onChange={(e) => setConfig({ ...config, impactThreshold: Number(e.target.value) })}
                    className="w-full rounded border border-slate-700 bg-slate-950 px-2 py-1"
                  />
                </label>
                <label className="space-y-1">
                  <span className="text-slate-400">Confirm Window (ms)</span>
                  <input
                    type="number"
                    step="1000"
                    min="10000"
                    max="30000"
                    value={config.confirmationDuration}
                    onChange={(e) => setConfig({ ...config, confirmationDuration: Number(e.target.value) })}
                    className="w-full rounded border border-slate-700 bg-slate-950 px-2 py-1"
                  />
                </label>
              </div>
              <button
                onClick={() => saveConfig(config)}
                className="rounded bg-sky-600 px-4 py-1.5 text-xs font-medium text-white hover:bg-sky-500"
              >
                Save Configuration
              </button>
            </div>

            <div className="space-y-4 rounded-lg border border-slate-800 bg-slate-900/60 p-4">
              <div className="text-sm font-semibold">Emergency Contacts (E.164)</div>
              <ul className="space-y-2 text-xs">
                {(config.contacts ?? []).map((c, idx) => (
                  <li
                    key={`${c.phone}-${idx}`}
                    className="flex items-center justify-between rounded border border-slate-800 bg-slate-950 px-3 py-2"
                  >
                    <span>
                      #{c.priority} {c.name} — <span className="font-mono text-sky-300">{c.phone}</span>
                    </span>
                    <button
                      onClick={() => {
                        const next = (config.contacts ?? []).filter((_, i) => i !== idx);
                        void saveConfig({
                          ...config,
                          contacts: next,
                          emergencyContact: next[0]?.phone ?? "",
                        });
                      }}
                      className="text-rose-400 hover:underline"
                    >
                      Remove
                    </button>
                  </li>
                ))}
              </ul>
              <form onSubmit={addContact} className="flex flex-wrap gap-2 text-xs">
                <input
                  type="text"
                  placeholder="Name"
                  value={newContactName}
                  onChange={(e) => setNewContactName(e.target.value)}
                  className="flex-1 rounded border border-slate-700 bg-slate-950 px-2 py-1.5"
                />
                <input
                  type="text"
                  placeholder="+8801712345678"
                  value={newContactPhone}
                  onChange={(e) => setNewContactPhone(e.target.value)}
                  className="flex-1 rounded border border-slate-700 bg-slate-950 px-2 py-1.5 font-mono"
                />
                <button
                  type="submit"
                  className="rounded bg-slate-800 px-3 py-1.5 font-medium text-slate-200 hover:bg-slate-700"
                >
                  Add
                </button>
              </form>
            </div>
          </div>
        )}

        {tab === "diagnostics" && (
          <div className="grid gap-6 lg:grid-cols-2">
            <div className="space-y-2 rounded-lg border border-slate-800 bg-slate-900/60 p-4 text-xs">
              <div className="mb-2 text-sm font-semibold">Device Health</div>
              <Row label="Firmware Version" value={telemetry.firmwareVersion ?? "-"} />
              <Row label="Uptime" value={`${telemetry.uptimeSec ?? 0} s`} />
              <Row label="Wi-Fi RSSI" value={`${telemetry.connectivity?.wifiRssi ?? 0} dBm`} />
              <Row label="GSM Registered" value={telemetry.connectivity?.gsmRegistered ? "YES" : "NO"} />
              <Row label="GSM CSQ" value={`${telemetry.connectivity?.gsmCsq ?? 99}`} />
              <Row label="GPS Satellites" value={`${telemetry.gps?.satellites ?? 0}`} />
            </div>

            <div className="space-y-3 rounded-lg border border-slate-800 bg-slate-900/60 p-4">
              <div className="flex items-center gap-2 text-sm font-semibold">
                <Terminal className="h-4 w-4 text-sky-400" /> Remote Commands
              </div>
              <div className="flex flex-wrap gap-2">
                {[
                  "BUZZER_TEST",
                  "SENSOR_DIAGNOSTICS",
                  "SYNC_CONFIGURATION",
                  "REQUEST_DEVICE_STATUS",
                  "RESTART_DEVICE",
                ].map((cmd) => (
                  <button
                    key={cmd}
                    onClick={() => sendCommand(cmd)}
                    className="rounded border border-slate-700 bg-slate-950 px-3 py-1.5 font-mono text-xs text-slate-200 hover:border-sky-500"
                  >
                    {cmd}
                  </button>
                ))}
              </div>
            </div>
          </div>
        )}

        {tab === "audit" && (
          <div className="overflow-x-auto rounded-lg border border-slate-800 bg-slate-900/60">
            <table className="w-full text-left text-xs">
              <thead className="border-b border-slate-800 text-slate-400">
                <tr>
                  <th className="p-3">Action</th>
                  <th className="p-3">Device</th>
                  <th className="p-3">Details</th>
                </tr>
              </thead>
              <tbody className="divide-y divide-slate-800">
                {auditLogs.map((log) => (
                  <tr key={log.id}>
                    <td className="p-3 font-mono text-sky-300">{log.action}</td>
                    <td className="p-3">{log.deviceId ?? "-"}</td>
                    <td className="p-3 text-slate-400">{log.eventId ?? log.commandType ?? log.actorUid ?? "-"}</td>
                  </tr>
                ))}
                {auditLogs.length === 0 && (
                  <tr>
                    <td colSpan={3} className="p-6 text-center text-slate-500">
                      No audit logs yet.
                    </td>
                  </tr>
                )}
              </tbody>
            </table>
          </div>
        )}
      </main>
    </div>
  );
}

function StatCard({
  icon,
  label,
  value,
  sub,
}: {
  icon: React.ReactNode;
  label: string;
  value: string;
  sub: string;
}) {
  return (
    <div className="rounded-lg border border-slate-800 bg-slate-900/70 p-4">
      <div className="mb-2 flex items-center justify-between text-xs text-slate-400">
        <span>{label}</span>
        {icon}
      </div>
      <div className="text-xl font-semibold text-slate-100">{value}</div>
      <div className="mt-1 font-mono text-xs text-slate-500">{sub}</div>
    </div>
  );
}

function Row({ label, value }: { label: string; value: string }) {
  return (
    <div className="flex justify-between border-b border-slate-800/60 py-1.5">
      <span className="text-slate-400">{label}</span>
      <span className="font-mono text-slate-200">{value}</span>
    </div>
  );
}
