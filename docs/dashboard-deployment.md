# SENTINEL V1.0 — Admin Dashboard Deployment Guide

## Local Development
1. Copy `admin-dashboard/.env.local.example` to `admin-dashboard/.env.local` and fill in your Firebase Web App credentials.
2. Start the dev server:
   ```powershell
   cd "d:\Uni Project\Labid_Accident_detc\admin-dashboard"
   npm install
   npm run dev
   ```
3. Open `http://localhost:3000` and sign in with an admin account that has `{ admin: true }` custom claim.

## Production Build
```powershell
npm run build
npm run start
```
Can be deployed to Vercel, Firebase App Hosting, or any Node.js host with the `NEXT_PUBLIC_FIREBASE_*` environment variables set.
