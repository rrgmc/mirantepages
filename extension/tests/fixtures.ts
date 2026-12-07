import type { Destinations } from "../src/lib/protocol";

/** A small destination tree, as listDestinations answers it. */
export function sampleDestinations(): Destinations {
  return {
    groups: [
      {
        id: "g-work",
        name: "Work",
        colour: "#436bd7",
        projects: [
          {
            id: "p-backend",
            name: "backend",
            tasks: [
              {
                id: "t-sw1234",
                name: "SW-1234",
                tabGroups: [
                  { id: "tg-review", name: "Review MR 13500", colour: "blue" },
                  { id: "tg-logs", name: "Logs", colour: "red" },
                ],
              },
              { id: "t-empty", name: "Empty task", tabGroups: [] },
            ],
          },
        ],
      },
      {
        id: "g-personal",
        name: "Personal",
        colour: "#188129",
        projects: [
          {
            id: "p-home",
            name: "home",
            tasks: [
              {
                id: "t-trip",
                name: "Trip",
                tabGroups: [{ id: "tg-hotels", name: "Hotels", colour: "green" }],
              },
            ],
          },
        ],
      },
    ],
    recent: ["tg-logs", "tg-gone", "tg-hotels"],
  };
}
