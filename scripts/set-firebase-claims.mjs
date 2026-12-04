// Usage:
//   $env:GOOGLE_APPLICATION_CREDENTIALS="C:\path\to\serviceAccount.json"
//   node scripts/set-firebase-claims.mjs admin <ADMIN_UID>
//   node scripts/set-firebase-claims.mjs device <DEVICE_UID> VEHICLE_001

import { initializeApp, applicationDefault } from "firebase-admin/app";
import { getAuth } from "firebase-admin/auth";

const [, , role, uid, deviceId = "VEHICLE_001"] = process.argv;

if (!role || !uid || (role !== "admin" && role !== "device")) {
  console.error("Usage: node set-firebase-claims.mjs <admin|device> <uid> [deviceId]");
  process.exit(1);
}

initializeApp({ credential: applicationDefault() });
const claims = role === "admin" ? { admin: true } : { deviceId };
await getAuth().setCustomUserClaims(uid, claims);
console.log(`Updated claims for ${uid}:`, claims);
