#include <bits/stdc++.h>
#include <ext/pb_ds/assoc_container.hpp>
#include <ext/pb_ds/tree_policy.hpp>
using namespace std;
using namespace __gnu_pbds;

struct Submission {int time; int pid; int status; long long seq;};

struct Team {
    string name;
    // per-problem tracking pre-freeze and during-freeze
    struct Prob {
        int wrong_total=0; // wrong attempts before first accept overall
        int wrong_pre_freeze=0; // wrong attempts before freeze (for display x in -x/y)
        bool solved=false;
        int solve_time=0;
        int frozen_wrong=0; // equals wrong_pre_freeze at time of entering frozen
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

static vector<Team>* gTeamsPtr;
struct RankCmpIdx {
    bool operator()(int a, int b) const {
        const Team &ta = (*gTeamsPtr)[a];
        const Team &tb = (*gTeamsPtr)[b];
        if (ta.solved != tb.solved) return ta.solved > tb.solved;
        if (ta.penalty != tb.penalty) return ta.penalty < tb.penalty;
        const auto &xa = ta.solve_times;
        const auto &xb = tb.solve_times;
        int i = (int)xa.size()-1, j = (int)xb.size()-1;
        while (i>=0 || j>=0) {
            int taT = (i>=0? xa[i]: INT_MIN);
            int tbT = (j>=0? xb[j]: INT_MIN);
            if (taT != tbT) return taT < tbT;
            --i; --j;
        }
        return ta.name < tb.name;
    }
};

typedef tree<int, null_type, RankCmpIdx, rb_tree_tag, tree_order_statistics_node_update> RankTree;

int main(){
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    unordered_map<string,int> team_index;
    vector<Team> teams;

    bool started=false;
    int duration=0, m=0; // problems count
    bool frozen=false; // scoreboard frozen state

    auto pid_of = [&](char c){return c-'A';};

    gTeamsPtr = &teams;
    RankTree rankTree;
    auto rebuild_rank = [&](){
        rankTree.clear();
        for (int i=0;i<(int)teams.size();i++) rankTree.insert(i);
    };
    auto flush_board = [&](){
        for (auto &t: teams){
            t.solved = 0; t.penalty = 0; t.solve_times.clear();
            for (int p=0;p<m;p++){
                auto &pr = t.probs[p];
                if (pr.solved && !pr.was_frozen){
                    t.solved++;
                    int wrong = pr.wrong_total;
                    int T = pr.solve_time;
                    t.penalty += 20*wrong + T;
                    t.solve_times.push_back(T);
                }
            }
            sort(t.solve_times.begin(), t.solve_times.end());
        }
        rebuild_rank();
        for (int r=0;r<(int)teams.size();r++){
            int ti = *rankTree.find_by_order(r);
            teams[ti].ranking = r+1;
        }
    };

    auto print_board = [&](){
        for (int r=0;r<(int)teams.size();r++){
            int ti = *rankTree.find_by_order(r);
            auto &t = teams[ti];
            cout << t.name << ' ' << (r+1) << ' ' << t.solved << ' ' << t.penalty;
            for (int p=0;p<m;p++){
                auto &pr = t.probs[p];
                if (pr.was_frozen){
                    int x = pr.frozen_wrong;
                    int y = pr.frozen_after;
                    if (x==0) cout << ' ' << "0/" << y;
                    else cout << ' ' << '-' << x << '/' << y;
                } else if (pr.solved){
                    int x = pr.wrong_total;
                    if (x==0) cout << ' ' << '+';
                    else cout << ' ' << '+' << x;
                } else {
                    int x = pr.wrong_total;
                    if (x==0) cout << ' ' << '.';
                    else cout << ' ' << '-' << x;
                }
            }
            cout << '\n';
        }
    };

    auto current_rank_index = [&](int ti){ return (int)rankTree.order_of_key(ti); };

    auto bump_after_unfreeze_output = [&](int improved_team){
        int pos = current_rank_index(improved_team);
        if (pos>0){
            int replaced = *rankTree.find_by_order(pos-1);
            cout << teams[improved_team].name << ' ' << teams[replaced].name << ' ' << teams[improved_team].solved << ' ' << teams[improved_team].penalty << '\n';
        }
    };

    long long seq_counter=0;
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
            pr.history.push_back({time,pid,status,seq_counter++});
            if (!frozen){
                if (!pr.solved){
                    if (status==0){
                        pr.solved=true; pr.solve_time=time;
                    } else {
                        pr.wrong_total++;
                        pr.wrong_pre_freeze++;
                    }
                }
            } else {
                // frozen phase: for problems unsolved pre-freeze, only count submissions in frozen_after, with frozen_wrong set at time of first frozen submission
                if (pr.was_frozen){
                    pr.frozen_after++;
                    if (!pr.solved){
                        if (status==0){
                            pr.solved=true; pr.solve_time=time;
                        } else {
                            pr.wrong_total++;
                        }
                    }
                } else {
                    // If problem already solved before freeze, it's not frozen even if submits now
                    if (!pr.solved){
                        // first submission on a not yet frozen problem during freeze makes it frozen
                        pr.was_frozen=true;
                        pr.frozen_wrong = pr.wrong_pre_freeze; // number before freeze
                        // count this submission into after
                        pr.frozen_after++;
                        if (status==0){
                            pr.solved=true; pr.solve_time=time;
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
                // iteratively unfreeze using rank tree
                while (true){
                    int chosen = -1, chosen_pid = -1;
                    for (int k=(int)teams.size()-1;k>=0;k--){
                        int ti = *rankTree.find_by_order(k);
                        for (int p=0;p<m;p++) if (teams[ti].probs[p].was_frozen) { chosen=ti; chosen_pid=p; break; }
                        if (chosen!=-1) break;
                    }
                    if (chosen==-1) break;
                    int pos_before = current_rank_index(chosen);
                    auto &pr = teams[chosen].probs[chosen_pid];
                    pr.was_frozen=false; pr.frozen_after=0;
                    if (pr.solved){
                        teams[chosen].solved++;
                        teams[chosen].penalty += 20*pr.wrong_total + pr.solve_time;
                        teams[chosen].solve_times.push_back(pr.solve_time);
                        sort(teams[chosen].solve_times.begin(), teams[chosen].solve_times.end());
                    }
                    rankTree.erase(chosen);
                    rankTree.insert(chosen);
                    int pos_after = current_rank_index(chosen);
                    if (pos_after < pos_before){ bump_after_unfreeze_output(chosen); }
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
                Submission ans{-1,-1,-1,-1};
                for (int p=0;p<m;p++){
                    auto &pr = teams[ti].probs[p];
                    for (auto &s: pr.history){
                        if ((pid_filter==-1 || s.pid==pid_filter) && (status_filter==-1 || s.status==status_filter)){
                            if (s.time > ans.time || (s.time==ans.time && s.seq > ans.seq)){ ans = s; }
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
