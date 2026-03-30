clear all
close all

set(0,'defaultfigureposition',[100,100,1200,1000], 'defaultaxesfontsize', 15, 'defaulttextfontsize', 15, 'defaultlinelinewidth',1.5);

% input data stuff
data = csvread('full_run_march_26.csv',1,0);


time = data(:,1);
cap = data(:,2);
con = data(:,4);
mass = data(:,6);

alc_start = 1683;
alc_switch = 4069;


%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%
%raw data

figure('name','Raw Data')
[ax1,h1,h2] = plotyy(time,cap,time,con);
hold on

plot(time,mass,'g','linewidth',2);
set(h1,'linewidth',2);
set(h2,'linewidth',2);

% markers for when the transitions happen
plot([alc_switch,alc_switch], [-200,1200], '--k','HandleVisibility','off');
plot([alc_start,alc_start], [-200,1200], '--k','HandleVisibility','off');

% sets the text at the top of the graph to label the periods
text(500,1150,'Init.')
text(alc_start+400,1150,'Methanol')
text(alc_switch+5600,1150,'IPA')

% titles/labels
title('Raw: Time vs. Capacitance and Conductance and Mass')
xlabel('Time (sec)')
ylabel(ax1(1), 'Mass (g) & Capacitance')
ylabel(ax1(2), 'Conductance')
legend({'Capacitance','Mass','Conductance'})

hold off

%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%
%spline derivative methods
% Source - https://stackoverflow.com/a/25269707
% Posted by craigim, modified by community. See post 'Timeline' for change history
% Retrieved 2026-03-27, License - CC BY-SA 3.0

function dy = splineDerivative(x,y)

 % the spline has continuous first and second derivatives
 pp = spline(x,y); % could also use pp = pchip(x,y);

 [breaks,coefs,K,r,d] = unmkpp(pp);
 % pre-allocate the coefficient vector
 dCoeff = zeros(K,r-1);

 % Columns are ordered from highest to lowest power. Both spline and pchip
 % return 4xn matrices, ordered from 3rd to zeroth power. (Thanks to the
 % anonymous person who suggested this edit).
 dCoeff(:, 1) = 3 * coefs(:, 1); % d(ax^3)/dx = 3ax^2;
 dCoeff(:, 2) = 2 * coefs(:, 2); % d(ax^2)/dx = 2ax;
 dCoeff(:, 3) = 1 * coefs(:, 3); % d(ax^1)/dx = a;

 dpp = mkpp(breaks,dCoeff,d);

 dy = ppval(dpp,x);
endfunction

%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%
%offset method

%Define the transition times
meth = 830;
ipa = 2024;

meth_update = 1200;

%apply a temp offset for the alcohol
meth_range = meth:ipa-1;
ipa_range = ipa:2920;

% a more linear section of the methanol period
meth_range_update = meth_update:ipa-1;

%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%
%moving average filter
windowsize = 100;
b = (1/windowsize)*ones(1,windowsize);
a = 1;

avg_cap = filter(b,a,cap);
avg_con = filter(b,a,con);
avg_mass = filter(b,a,mass);

% derivative using dy function
capacitance_der = splineDerivative(time,avg_cap);
conductance_der = splineDerivative(time,avg_con);

% plot filtered data
figure('name','Filtered Data')
[ax2,h3,h4] = plotyy(time,avg_cap,time,avg_con);
hold on
plot(time,avg_mass,'g','linewidth',2)
plot([alc_switch,alc_switch], [-200,1200], '--k','HandleVisibility','off');
plot([alc_start,alc_start], [-200,1200], '--k','HandleVisibility','off');

set(h3,'linewidth',2);
set(h4,'linewidth',2);

% sets the text at the top of the graph to label the periods
text(500,1150,'Init.')
text(alc_start+400,1150,'Methanol')
text(alc_switch+5600,1150,'IPA')

% titles/labels
title('Filtered: Time vs. Capacitance and Conductance and Mass')
xlabel('Time (sec)')
ylabel(ax2(1), 'Mass (g) & Capacitance')
ylabel(ax2(2), 'Conductance')
legend({'Capacitance','Mass','Conductance'})
hold off

% plot filtered data + cap spline derivative + con spline derivative
figure('name','Filtered Data plus Capacitance and Conductance Spline Derivatives')
subplot(3,1,1)
[ax3,h5,h6] = plotyy(time,avg_cap,time,avg_con);
hold on
plot(time,avg_mass,'g','linewidth',2)
plot([alc_switch,alc_switch], [-200,1200], '--k','HandleVisibility','off');
plot([alc_start,alc_start], [-200,1200], '--k','HandleVisibility','off');

set(h5,'linewidth',2);
set(h6,'linewidth',2);

% sets the text at the top of the graph to label the periods
text(500,1050,'Init.')
text(alc_start+400,1050,'Methanol')
text(alc_switch+5600,1050,'IPA')

% titles/labels
title('Filtered Data vs. Capacitance and Conductance and Mass')
xlabel('Time (sec)')
ylabel(ax3(1), 'Mass (g) & Capacitance')
ylabel(ax3(2), 'Conductance')
legend({'Capacitance','Mass','Conductance'})
hold off

subplot(3,1,2)
plot(time,capacitance_der,'linewidth',2)
hold on
plot([alc_switch,alc_switch], [-5,5], '--k','HandleVisibility','off');
plot([alc_start,alc_start], [-5,5], '--k','HandleVisibility','off');

% sets the text at the top of the graph to label the periods
text(500,4.5,'Init.')
text(alc_start+400,4.5,'Methanol')
text(alc_switch+5600,4.5,'IPA')

% titles/labels
title('Time vs. Capacitance Derivative')
xlabel('Time (sec)')
ylabel('Capacitance/Second')
hold off

subplot(3,1,3)
plot(time,conductance_der,'linewidth',2)
hold on
plot([alc_switch,alc_switch], [-200,400], '--k','HandleVisibility','off');
plot([alc_start,alc_start], [-200,400], '--k','HandleVisibility','off');

% sets the text at the top of the graph to label the periods
text(500,320,'Init.')
text(alc_start+400,320,'Methanol')
text(alc_switch+5600,320,'IPA')

% titles/labels
title('Time vs. Conductance Derivative')
xlabel('Time (sec)')
ylabel('Conductance/Second')
hold off

%plots of the different alcohol periods
figure('name','Alcohol Periods')
subplot(3,1,1)
[ax4,h7,h8] = plotyy(time(meth_range),avg_cap(meth_range),time(meth_range),avg_con(meth_range));
hold on
plot(time(meth_range),avg_mass(meth_range),'g','linewidth',2);

set(h7,'linewidth',2);
set(h8,'linewidth',2);

title('Methanol Period: Time vs. Capacitance and Conductance and Mass')
xlabel('Time (sec)')
ylabel(ax4(1), 'Mass (g) & Capacitance')
ylabel(ax4(2), 'Conductance')
grid on
legend({'Capacitance','Mass','Conductance'})
hold off

subplot(3,1,2)
[ax5,h9,h10] = plotyy(time(meth_range_update),avg_cap(meth_range_update),time(meth_range_update),avg_con(meth_range_update));
hold on
plot(time(meth_range_update),avg_mass(meth_range_update),'g','linewidth',2);

set(h9,'linewidth',2);
set(h10,'linewidth',2);

title('Refined Methanol Period: Time vs. Capacitance and Conductance and Mass')
xlabel('Time (sec)')
ylabel(ax5(1), 'Mass (g) & Capacitance')
ylabel(ax5(2), 'Conductance')
grid on
legend({'Capacitance','Mass','Conductance'})
hold off

subplot(3,1,3)
[ax6,h11,h12] = plotyy(time(ipa_range),avg_cap(ipa_range),time(ipa_range),avg_con(ipa_range));
hold on
plot(time(ipa_range),avg_mass(ipa_range),'g','linewidth',2);

set(h11,'linewidth',2);
set(h12,'linewidth',2);

title('IPA Period: Time vs. Capacitance and Conductance and Mass')
xlabel('Time (sec)')
ylabel(ax6(1), 'Mass (g) & Capacitance')
ylabel(ax6(2), 'Conductance')
grid on
legend({'Capacitance','Mass','Conductance'})
hold off

%derivatives of the different alcohol periods
meth_cap_period_der = splineDerivative(time(meth_range_update),avg_cap(meth_range_update));
meth_con_period_der = splineDerivative(time(meth_range_update),avg_con(meth_range_update));

ipa_cap_period_der = splineDerivative(time(ipa_range),avg_cap(ipa_range));
ipa_con_period_der = splineDerivative(time(ipa_range),avg_con(ipa_range));

%average derivative number over period
meth_cap_der_avg = mean(meth_cap_period_der);
ipa_cap_der_avg = mean(ipa_cap_period_der);

meth_con_der_avg = mean(meth_con_period_der);
ipa_con_der_avg = mean(ipa_con_period_der);

%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%
% other derivative option
meth_cap_period_der1 = gradient(avg_cap(meth_range_update))./gradient(time(meth_range_update));
meth_con_period_der1 = gradient(avg_con(meth_range_update))./gradient(time(meth_range_update));

ipa_cap_period_der1 = gradient(avg_cap(ipa_range))./gradient(time(ipa_range));
ipa_con_period_der1 = gradient(avg_con(ipa_range))./gradient(time(ipa_range));

%average derivative number over a period
meth_cap_der_avg1 = mean(meth_cap_period_der1);
ipa_cap_der_avg1 = mean(ipa_cap_period_der1);

meth_con_der_avg1 = mean(meth_con_period_der1);
ipa_con_der_avg1 = mean(ipa_con_period_der1);

fprintf('\n')
fprintf('spline derivative methanol period cap value:\t\t%.3f\n',meth_cap_der_avg)
fprintf('spline derivative ipa period cap value:\t\t\t%.3f\n',ipa_cap_der_avg)
fprintf('spline derivative methanol period con value:\t\t%.3f\n',meth_con_der_avg)
fprintf('spline derivative ipa period con value:\t\t\t%.3f\n',ipa_con_der_avg)
fprintf('\n\n')
fprintf('gradient derivative methanol period cap value:\t\t%.3f\n',meth_cap_der_avg1)
fprintf('gradient derivative ipa period cap value:\t\t%.3f\n',ipa_cap_der_avg1)
fprintf('gradient derivative methanol period con value:\t\t%.3f\n',meth_con_der_avg1)
fprintf('gradient derivative ipa period con value:\t\t%.3f\n',ipa_con_der_avg1)

%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%
%figures

%cap period comparison der
figure('name','Capacitance Period Comparison Spline Derivative')
%methanol
subplot(2,1,1)
plot(time(meth_range_update),meth_cap_period_der)
hold on

yline(meth_cap_der_avg)
text(2000 + 100,meth_cap_der_avg + .01, num2str(meth_cap_der_avg, '%.3f'))

title('Methanol Period: Time vs. Capacitance Spline Derivative')
xlabel('Time (sec)')
ylabel('Capacitance/Second')
grid on
hold off

%ipa
subplot(2,1,2)
plot(time(ipa_range),ipa_cap_period_der)
hold on

yline(ipa_cap_der_avg)
text(4000 + 250,ipa_cap_der_avg - .01, num2str(ipa_cap_der_avg, '%.3f'))


title('IPA Period: Time vs. Capacitance Spline Derivative')
xlabel('Time (sec)')
ylabel('Capacitance/Second')
grid on
hold off

%con period comparison der
figure('name', 'Conductance Period Comparison Spline Derivative')
%methanol
subplot(2,1,1)
plot(time(meth_range_update),meth_con_period_der, 'r')
hold on

yline(meth_con_der_avg)
text(2000 + 100,meth_con_der_avg + .5, num2str(meth_con_der_avg, '%.3f'))

title('Methanol Period: Time vs. Conductance Spline Derivative')
xlabel('Time (sec)')
ylabel('Conductance/Second')
grid on
hold off

%ipa
subplot(2,1,2)
plot(time(ipa_range),ipa_con_period_der, 'r')
hold on
text(4000 + 250,ipa_con_der_avg + .35, num2str(ipa_con_der_avg, '%.3f'))

yline(ipa_con_der_avg)

title('IPA Period: Time vs. Conductance Spline Derivative')
xlabel('Time (sec)')
ylabel('Conductance/Second')
grid on
hold off

%cap period comparison der1
figure('name', 'Capacitance Period Comparison Gradient Derivative')
%methanol
subplot(2,1,1)
plot(time(meth_range_update),meth_cap_period_der1)
hold on

yline(meth_cap_der_avg1)
text(2000 + 100,meth_cap_der_avg1 + .0075, num2str(meth_cap_der_avg1, '%.3f'))

title('Methanol Period: Time vs. Capacitance Gradient Derivative')
xlabel('Time (sec)')
ylabel('Capacitance/Second')
grid on
hold off

%ipa
subplot(2,1,2)
plot(time(ipa_range),ipa_cap_period_der1)
hold on

yline(ipa_cap_der_avg1)
text(4000 + 250,ipa_cap_der_avg1 - .005, num2str(ipa_cap_der_avg1, '%.3f'))
title('IPA Period: Time vs. Capacitance Gradient Derivative')
xlabel('Time (sec)')
ylabel('Capacitance/Second')
grid on
hold off

%con period comparison der1
figure('name', 'Conductance Period Comparison Gradient Derivative')
%methanol
subplot(2,1,1)
plot(time(meth_range_update),meth_con_period_der1, 'r')
hold on

yline(meth_con_der_avg1)
text(2000 + 100,meth_con_der_avg1 + .5, num2str(meth_con_der_avg1, '%.3f'))


title('Methanol Period: Time vs. Conductance Gradient Derivative')
xlabel('Time (sec)')
ylabel('Conductance/Second')
grid on
hold off

%ipa
subplot(2,1,2)
plot(time(ipa_range),ipa_con_period_der1, 'r')
hold on

yline(ipa_con_der_avg1)
text(4000 + 250,ipa_con_der_avg1 + .2, num2str(ipa_con_der_avg1, '%.3f'))

title('IPA Period: Time vs. Conductance Gradient Derivative')
xlabel('Time (sec)')
ylabel('Conductance/Second')
grid on
hold off

%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%
%save all figures

% Get all open figure handles
figHandles = get(0, 'Children');

% Loop through handles and save
for i = 1:length(figHandles)
    fig = figHandles(i);
    name = strrep(get(fig, 'name'),' ','_');
    filename = sprintf('figures/%s.png', name);
    fprintf('%d:\n\tFigure Title: \t%s\n\tFilename:\t%s\n',i,name, filename)

    % Use print to save
    print(fig, filename, '-dpng');
end
