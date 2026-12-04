"use client";

import { useEffect, useRef } from "react";
import L from "leaflet";
import "leaflet/dist/leaflet.css";

interface LiveMapProps {
  latitude: number;
  longitude: number;
  gpsValid: boolean;
  route: Array<[number, number]>;
}

export default function LiveMap({ latitude, longitude, gpsValid, route }: LiveMapProps) {
  const containerRef = useRef<HTMLDivElement | null>(null);
  const mapRef = useRef<L.Map | null>(null);
  const markerRef = useRef<L.CircleMarker | null>(null);
  const polyRef = useRef<L.Polyline | null>(null);

  // Default to Dhaka coordinates if no GPS fix yet
  const center: [number, number] = gpsValid ? [latitude, longitude] : [23.8103, 90.4125];

  useEffect(() => {
    if (!containerRef.current || mapRef.current) return;
    const map = L.map(containerRef.current).setView(center, gpsValid ? 15 : 12);
    L.tileLayer("https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png", {
      attribution: "&copy; OpenStreetMap contributors",
    }).addTo(map);

    markerRef.current = L.circleMarker(center, {
      radius: 8,
      color: "#38bdf8",
      fillColor: "#0ea5e9",
      fillOpacity: 0.9,
    }).addTo(map);

    polyRef.current = L.polyline([], { color: "#38bdf8", weight: 3 }).addTo(map);
    mapRef.current = map;

    return () => {
      map.remove();
      mapRef.current = null;
    };
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, []);

  useEffect(() => {
    if (!mapRef.current || !markerRef.current || !polyRef.current) return;
    if (gpsValid) {
      markerRef.current.setLatLng([latitude, longitude]);
      mapRef.current.panTo([latitude, longitude]);
      polyRef.current.setLatLngs(route);
    }
  }, [latitude, longitude, gpsValid, route]);

  return <div ref={containerRef} className="h-80 w-full rounded-lg border border-slate-800 bg-slate-950" />;
}
