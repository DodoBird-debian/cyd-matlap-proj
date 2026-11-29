% Experiment 2 - statistics and elementwise operators
clear;
Temp=[48 59 65 56 51;36 42 47 41 39;55 58 60 52 48];
disp('Size / column mean / row mean');
disp(size(Temp)); disp(mean(Temp)); disp(mean(Temp,2));
disp('Column maxima / sorted values');
disp(max(Temp)); disp(sort(Temp));
t36=[-3.6 3.6]; disp(round(t36)); disp(fix(t36));
R=[100 220 330]; V=9; P=V^2./R;
disp('Resistor powers'); disp(P);
assert(max(max(Temp))==65); assert(sum([1 2 3])==6);
disp('Lab 02 OK');
