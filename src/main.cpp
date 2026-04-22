#include <bits/stdc++.h>
using namespace std;

struct Submission {int time; int pid; int status;};

struct Team {
    string name;
    // per-problem tracking pre-freeze and during-freeze
    struct Prob {
        int wrong_before=0; // wrong attempts before accept or before freeze
        bool solved=false;
        int solve_time=0;
        int first_accept_time=0; // same as solve_time when solved
        int frozen_wrong=0; // wrong before freeze when problem enters frozen
        int frozen_after=0; // submissions after freeze
        bool was_frozen=false; // problem entered frozen state
        // full submission history for queries
        vector<Submission> history;
    };
    vector<Prob> probs;
    // ranking metrics based on last flush and excluding frozen problems
    int solved=0;
    int penalty=0;
    vector<int> solve_times; // for tie-break: sorted descending (we'll keep ascending and compare reversed)
    int ranking=0; // last flushed ranking position (1-based)
};

struct RankKey {
    int solved;
    int penalty;
    vector<int> times; // ascending
    string name;
};

struct RankCmp {
    bool operator()(const RankKey &a, const RankKey &b) const {
        if (a.solved != b.solved) return a.solved > b.solved;
        if (a.penalty != b.penalty) return a.penalty < b.penalty;
        // compare maximum solve time smaller wins; our times ascending: compare from back
        int i = (int)a.times.size()-1, j = (int)b.times.size()-1;
        while (i>=0 || j>=0) {
            int ta = (i>=0? a.times[i]: INT_MIN);
            int tb = (j>=0? b.times[j]: INT_MIN);
            if (ta != tb) return ta < tb;
            --i; --j;
        }
        return a.name < b.name;
    }
};

int main(){
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    unordered_map<string,int> team_index;
    vector<Team> teams;

    bool started=false;
    int duration=0, m=0; // problems count
    bool frozen=false; // scoreboard frozen state

    auto pid_of = [&](char c){return c-'A';};

    auto flush_board = [&](){
        // recompute ranking metrics excluding frozen problems
        for (auto &t: teams){
            t.solved = 0; t.penalty = 0; t.solve_times.clear();
            for (int p=0;p<m;p++){
                auto &pr = t.probs[p];
                if (pr.solved){
                    // include if not frozen; spec: factors do not include frozen problems
                    if (!pr.was_frozen){
                        t.solved++;
                        int wrong_before = pr.wrong_before; // wrong before first accept
                        int T = pr.solve_time;
                        t.penalty += 20*wrong_before + T;
                        t.solve_times.push_back(T);
                    }
                }
            }
            sort(t.solve_times.begin(), t.solve_times.end());
        }
        // compute rankings according to comparator
        vector<RankKey> keys; keys.reserve(teams.size());
        for (auto &t: teams){
            keys.push_back({t.solved, t.penalty, t.solve_times, t.name});
        }
        vector<int> idx(teams.size()); iota(idx.begin(), idx.end(), 0);
        stable_sort(idx.begin(), idx.end(), [&](int a, int b){
            RankKey ka{teams[a].solved, teams[a].penalty, teams[a].solve_times, teams[a].name};
            RankKey kb{teams[b].solved, teams[b].penalty, teams[b].solve_times, teams[b].name};
            RankCmp cmp; return cmp(ka,kb);
        });
        // assign rankings
        for (int r=0;r<(int)idx.size();r++) teams[idx[r]].ranking = r+1;
    };

    auto print_board = [&](){
        // order by ranking (last flushed order)
        vector<int> order(teams.size()); iota(order.begin(), order.end(), 0);
        stable_sort(order.begin(), order.end(), [&](int a,int b){return teams[a].ranking < teams[b].ranking;});
        for (int ti: order){
            auto &t = teams[ti];
            cout << t.name << ' ' << t.ranking << ' ' << t.solved << ' ' << t.penalty;
            for (int p=0;p<m;p++){
                auto &pr = t.probs[p];
                if (pr.was_frozen){
                    int x = pr.frozen_wrong;
                    int y = pr.frozen_after;
                    if (x==0) cout << ' ' << "0/" << y;
                    else cout << ' ' << '-' << x << '/' << y;
                } else if (pr.solved){
                    int x = pr.wrong_before;
                    if (x==0) cout << ' ' << '+';
                    else cout << ' ' << '+' << x;
                } else {
                    int x = pr.wrong_before;
                    if (x==0) cout << ' ' << '.';
                    else cout << ' ' << '-' << x;
                }
            }
            cout << '\n';
        }
    };

    auto compute_current_order = [&](){
        // order considering current non-frozen solved; same as flush_board comparator
        vector<int> idx(teams.size()); iota(idx.begin(), idx.end(), 0);
        stable_sort(idx.begin(), idx.end(), [&](int a,int b){
            RankKey ka{teams[a].solved, teams[a].penalty, teams[a].solve_times, teams[a].name};
            RankKey kb{teams[b].solved, teams[b].penalty, teams[b].solve_times, teams[b].name};
            RankCmp cmp; return cmp(ka,kb);
        });
        return idx;
    };

    auto bump_after_unfreeze_output = [&](int improved_team){
        // After unfreeze changed rankings, output line: t1 t2 solved penalty of improved team
        auto order = compute_current_order();
        int pos = find(order.begin(), order.end(), improved_team) - order.begin();
        if (pos>0){
            int replaced = order[pos-1];
            cout << teams[improved_team].name << ' ' << teams[replaced].name << ' ' << teams[improved_team].solved << ' ' << teams[improved_team].penalty << '\n';
        }
    };

    string cmd;
    while (cin >> cmd){
        if (cmd == "ADDTEAM"){
            string name; cin >> name;
            if (started){
                cout << "[Error]Add failed: competition has started.\n";
                continue;
            }
            if (team_index.count(name)){
                cout << "[Error]Add failed: duplicated team name.\n";
                continue;
            }
            Team t; t.name = name; t.probs.clear();
            teams.push_back(move(t));
            team_index[name] = (int)teams.size()-1;
            cout << "[Info]Add successfully.\n";
        } else if (cmd == "START"){
            string DURATION; int duration_time; string PROBLEM; int problem_count;
            cin >> DURATION >> duration_time >> PROBLEM >> problem_count;
            if (started){
                cout << "[Error]Start failed: competition has started.\n";
                continue;
            }
            started = true; duration = duration_time; m = problem_count;
            for (auto &t: teams){ t.probs.assign(m, Team::Prob()); }
            // initial ranking by lexicographic order
            vector<int> idx(teams.size()); iota(idx.begin(), idx.end(), 0);
            stable_sort(idx.begin(), idx.end(), [&](int a,int b){return teams[a].name < teams[b].name;});
            for (int r=0;r<(int)idx.size();r++) teams[idx[r]].ranking = r+1;
            cout << "[Info]Competition starts.\n";
        } else if (cmd == "SUBMIT"){
            string problem_name, BY, team_name, WITH, status_str, AT; int time;
            cin >> problem_name >> BY >> team_name >> WITH >> status_str >> AT >> time;
            int pid = pid_of(problem_name[0]);
            int ti = team_index[team_name];
            int status = -1;
            if (status_str=="Accepted") status=0;
            else if (status_str=="Wrong_Answer") status=1;
            else if (status_str=="Runtime_Error") status=2;
            else if (status_str=="Time_Limit_Exceed") status=3;

            auto &pr = teams[ti].probs[pid];
            pr.history.push_back({time,pid,status});
            if (!frozen){
                if (!pr.solved){
                    if (status==0){
                        pr.solved=true; pr.solve_time=time; pr.first_accept_time=time;
                    } else {
                        pr.wrong_before++;
                    }
                }
            } else {
                // frozen phase: for problems unsolved pre-freeze, only count submissions in frozen_after, with frozen_wrong set at time of first frozen submission
                if (pr.was_frozen){
                    pr.frozen_after++;
                    if (!pr.solved){
                        if (status==0){
                            pr.solved=true; pr.solve_time=time; pr.first_accept_time=time;
                        } else {
                            // incorrect submissions during freeze do not change frozen_wrong
                        }
                    }
                } else {
                    // If problem already solved before freeze, it's not frozen even if submits now
                    if (!pr.solved){
                        // first submission on a not yet frozen problem during freeze makes it frozen
                        pr.was_frozen=true;
                        pr.frozen_wrong = pr.wrong_before; // number before freeze
                        // count this submission into after
                        pr.frozen_after++;
                        if (status==0){
                            pr.solved=true; pr.solve_time=time; pr.first_accept_time=time;
                        }
                    } else {
                        // solved before freeze -> no frozen state
                        // submissions during freeze do nothing for board
                    }
                }
            }
        } else if (cmd == "FLUSH"){
            flush_board();
            cout << "[Info]Flush scoreboard.\n";
        } else if (cmd == "FREEZE"){
            if (frozen){
                cout << "[Error]Freeze failed: scoreboard has been frozen.\n";
            } else {
                frozen = true;
                cout << "[Info]Freeze scoreboard.\n";
            }
        } else if (cmd == "SCROLL"){
            if (!frozen){
                cout << "[Error]Scroll failed: scoreboard has not been frozen.";
            } else {
                // scroll process
                cout << "[Info]Scroll scoreboard.\n";
                // Before scrolling: first flush, then output that board
                flush_board();
                print_board();
                // iteratively unfreeze: repeatedly pick lowest-ranked team with frozen problems, unfreeze smallest pid among their frozen problems
                while (true){
                    // find current order (after last unfreeze effects)
                    auto order = compute_current_order();
                    // find lowest-ranked team with frozen problems
                    int chosen = -1; int chosen_pid = -1;
                    for (int k=(int)order.size()-1;k>=0;k--){
                        int ti = order[k];
                        // any frozen problems?
                        int spid=-1;
                        for (int p=0;p<m;p++) if (teams[ti].probs[p].was_frozen) { spid=p; break; }
                        if (spid!=-1){ chosen=ti; chosen_pid=spid; break; }
                    }
                    if (chosen==-1) break; // done
                    // Unfreeze chosen problem with smallest pid
                    // We need to update ranking metrics to include solved status for this problem if solved during freeze
                    auto &pr = teams[chosen].probs[chosen_pid];
                    // Before unfreeze, this problem contributes as frozen display; after unfreeze, it becomes normal solved/unsolved
                    bool preSolvedIncluded = false; // was counted before? If solved before freeze, was_frozen false so not here.
                    // On unfreeze, clear frozen flags
                    pr.was_frozen=false; pr.frozen_after=0; // display changes
                    // If solved, then include into ranking metrics
                    int before_solved = teams[chosen].solved;
                    int before_penalty = teams[chosen].penalty;
                    vector<int> before_times = teams[chosen].solve_times;
                    if (pr.solved){
                        // add this problem to ranking counts
                        teams[chosen].solved++;
                        teams[chosen].penalty += 20*pr.wrong_before + pr.solve_time;
                        teams[chosen].solve_times.push_back(pr.solve_time);
                        sort(teams[chosen].solve_times.begin(), teams[chosen].solve_times.end());
                    }
                    // After unfreeze, check if ranking changed (team moved up)
                    auto order2 = compute_current_order();
                    int pos1 = find(order.begin(), order.end(), chosen) - order.begin();
                    int pos2 = find(order2.begin(), order2.end(), chosen) - order2.begin();
                    if (pos2 < pos1){
                        // ranking improved; output change line
                        bump_after_unfreeze_output(chosen);
                    }
                }
                // end of scrolling, frozen lifted
                frozen=false;
                // After scrolling finished, output final board
                flush_board();
                print_board();
            }
        } else if (cmd == "QUERY_RANKING"){
            string team_name; cin >> team_name;
            if (!team_index.count(team_name)){
                cout << "[Error]Query ranking failed: cannot find the team.\n";
            } else {
                cout << "[Info]Complete query ranking.\n";
                if (frozen) cout << "[Warning]Scoreboard is frozen. The ranking may be inaccurate until it were scrolled.\n";
                int ti = team_index[team_name];
                cout << teams[ti].name << " NOW AT RANKING " << teams[ti].ranking << '\n';
            }
        } else if (cmd == "QUERY_SUBMISSION"){
            string team_name, WHERE, PROBLEM_EQ, problem_q, AND, STATUS_EQ, status_q;
            cin >> team_name >> WHERE >> PROBLEM_EQ >> problem_q >> AND >> STATUS_EQ >> status_q;
            if (!team_index.count(team_name)){
                cout << "[Error]Query submission failed: cannot find the team.\n";
            } else {
                cout << "[Info]Complete query submission.\n";
                int ti = team_index[team_name];
                int pid_filter = -1; if (problem_q != "ALL") pid_filter = pid_of(problem_q[0]);
                int status_filter = -1; if (status_q != "ALL"){
                    if (status_q=="Accepted") status_filter=0;
                    else if (status_q=="Wrong_Answer") status_filter=1;
                    else if (status_q=="Runtime_Error") status_filter=2;
                    else if (status_q=="Time_Limit_Exceed") status_filter=3;
                }
                // traverse history to find last matching
                Submission ans{-1,-1,-1};
                for (int p=0;p<m;p++){
                    auto &pr = teams[ti].probs[p];
                    for (auto &s: pr.history){
                        if ((pid_filter==-1 || s.pid==pid_filter) && (status_filter==-1 || s.status==status_filter)){
                            if (s.time >= ans.time){ ans = s; }
                        }
                    }
                }
                if (ans.time==-1){
                    cout << "Cannot find any submission.\n";
                } else {
                    char pname = 'A' + ans.pid;
                    string stat; if (ans.status==0) stat="Accepted"; else if (ans.status==1) stat="Wrong_Answer"; else if (ans.status==2) stat="Runtime_Error"; else stat="Time_Limit_Exceed";
                    cout << team_name << ' ' << pname << ' ' << stat << ' ' << ans.time << '\n';
                }
            }
        } else if (cmd == "END"){
            cout << "[Info]Competition ends.\n";
            break;
        }
    }
    return 0;
}
