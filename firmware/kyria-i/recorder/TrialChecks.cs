// SPDX-License-Identifier: GPL-2.0-or-later
using System;
using System.Linq;

static class TrialChecks {
    // Resolve by header name so extensions cannot silently change the checks.
    public static string Reason(string[][] rows,int baud,bool idle,bool focusLost,bool rejected) {
        int consumed=16+Array.IndexOf(Fields.Names,"Consumed");
        int remote=16+Array.IndexOf(Fields.Names,"RemoteRx");
        int speed=16+Array.IndexOf(Fields.Names,"Baud");
        int flags=16+Array.IndexOf(Fields.Names,"OptionsFlags");
        int replies=16+Array.IndexOf(Fields.Names,"RttN");
        if(rejected) return "A timing counter, profile or link check failed. Inspect the CSV.";
        if(rows.Any(r=>r[2]!=(r[3]=="USB"?"Left":"Right") || r[speed]!=baud.ToString() || r[flags]!="1"))
            return "USB side, baud or profile changed.";
        if(!rows.Any(r=>r[3]=="USB" && r[replies]!="0"))return "No split replies.";
        if(focusLost)return "Window lost focus during the countdown.";
        if(idle && rows.Any(r=>r[consumed]!="0"))return "Activity recorded during idle.";
        if(!idle && (!rows.Any(r=>r[3]=="USB" && r[consumed]!="0") ||
                     !rows.Any(r=>r[3]=="USB" && r[remote]!="0")))return "Missing input from one half.";
        return "";
    }
}
