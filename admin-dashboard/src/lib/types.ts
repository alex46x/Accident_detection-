export interface DeviceTelemetry {
  status?: string;
  state?: string;
  firmwareVersion?: string;
  uptimeSec?: number;
  lastSeen?: number;
  gps?: {
    valid: boolean;
    latitude: number;
    longitude: number;
    speedKmh: number;
    satellites: number;
  };
  sensors?: {
    accelX: number;
    accelY: number;
    accelZ: number;
    gyroX: number;
    gyroY: number;
    gyroZ: number;
    heartRateBpm: number;
    heartRateValid: boolean;
    mq3Mv: number;
    mq3Warning: boolean;
  };
  battery?: {
    voltage: number;
    percent: number;
    powerLoss: boolean;
  };
  connectivity?: {
    wifiRssi: number;
    gsmRegistered: boolean;
    gsmCsq: number;
  };
  latestAlert?: {
    eventId: string;
    eventType: string;
    reason: string;
    impact: number;
    latitude: number;
    longitude: number;
    gpsValid: boolean;
    timestampMs: number;
    verificationStatus: string;
  };
}

export interface DeviceConfig {
  detectionEnabled: boolean;
  maintenanceMode: boolean;
  buzzerEnabled: boolean;
  smsEnabled: boolean;
  callEnabled: boolean;
  confirmationDuration: number;
  impactThreshold: number;
  telemetryInterval: number;
  emergencyContact: string;
  version: number;
  contacts?: Array<{ name: string; phone: string; priority: number }>;
}

export interface AccidentRecord {
  id: string;
  deviceId: string;
  eventType: string;
  reason?: string;
  timestampMs?: number;
  latitude?: number;
  longitude?: number;
  gpsValid?: boolean;
  speed?: number;
  impact?: number;
  tiltDeg?: number;
  heartRateBpm?: number;
  mq3Warning?: boolean;
  notificationStatus?: string;
  verificationStatus?: string;
  backendStatus?: string;
}

export interface AuditLogRecord {
  id: string;
  action: string;
  deviceId?: string;
  eventId?: string;
  commandType?: string;
  actorUid?: string;
  timestamp?: { seconds: number };
}
