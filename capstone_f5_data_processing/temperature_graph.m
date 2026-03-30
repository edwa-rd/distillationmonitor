clear all
close all

set(0,'defaultfigureposition',[100,100,1200,1000], 'defaultaxesfontsize', 15, 'defaulttextfontsize', 15, 'defaultlinelinewidth',1.5);

% input data stuff
data = csvread('full_run_march_26.csv',1,0);

time = data(:,1);
cap = data(:,2);
con = data(:,4);
mass = data(:,6);

temp = data(:,7);
temp_in = data(:,8);
flow = data(:,9);

alc_start = 1683;
alc_switch = 4069;

%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%
%egregious outlier removal

for i = 1:length(time)
  if temp(i) > 100 | temp(i) < 0
    temp(i) = temp(i-1);
  endif
  if temp_in(i) > 100 | temp_in(i) < 0
    temp_in(i) = temp_in(i-1);
  endif
  if flow(i) > 100 | flow(i) < 0
    flow(i) = flow(i-1);
  endif
end

%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%
%moving average filter
windowsize = 100;
b = (1/windowsize)*ones(1,windowsize);
a = 1;

avg_temp = filter(b,a,temp);
avg_temp_in = filter(b,a,temp_in);
avg_flow = filter(b,a,flow);

%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%
%Max temp, min temp
temp_max = max(max(avg_temp(500:end)), max(avg_temp_in(500:end)));
temp_min = min(min(avg_temp(500:end)), min(avg_temp_in(500:end)));

%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%
%figures

% all temps against time plus flow
figure('name', 'Raw Temperatures and Flow')
[ax1,h1,h2] = plotyy(time,temp,time,flow);
hold on
plot(time,temp_in, 'g');

set(ax1, 'xtick', time(1):1500:time(end));
set(ax1(1), 'ytick', 0:5:ylim()(2)+5);
set(ax1(2), 'ytick', 0:5:ylim()(2)+5);

% markers for when the transitions happen
plot([alc_switch,alc_switch], [0,65], '--k','HandleVisibility','off');
plot([alc_start,alc_start], [0,65], '--k','HandleVisibility','off');

% titles/labels
title('Raw: Time vs. Tracking Temperature and Temperature In and Flow Counts')
xlabel('Time (sec)')
ylabel(ax1(1), 'Temperaturea (deg. C)')
ylabel(ax1(2), 'Flow Counts')

legend('Tracking Temperature', 'Temperature In', 'Flow Counts')

hold off

% filtered temps against time plus flow
figure('name', 'Filtered Temperatures and Flow')
[ax2,h3,h4] = plotyy(time,avg_temp, time, avg_flow);
hold on
xticks([])
plot(time,avg_temp_in, 'linewidth', 2, 'g');



set(h3, 'linewidth', 2);
set(h4, 'linewidth', 2);
set(ax2, 'xtick', time(1):1500:time(end));
set(ax2(1), 'ytick', 0:5:ylim()(2)+5);
set(ax2(2), 'ytick', 0:5:ylim()(2)+5);

% markers for when the transitions happen
plot([alc_switch,alc_switch], [0,60], '--k','HandleVisibility','off');
plot([alc_start,alc_start], [0,60], '--k','HandleVisibility','off');

text(500,58.5,'Init.')
text(alc_start+500,58.5,'Methanol')
text(alc_switch+6600,58.5,'IPA')

% titles/labels
title('Filtered: Time vs. Tracking Temperature and Temperature In and Flow Counts')
xlabel('Time (sec)')
ylabel(ax2(1), 'Temperaturea (deg. C)')
ylabel(ax2(2), 'Flow Counts')

legend('Tracking Temperature', 'Temperature In', 'Flow Counts')

% temp bounds
yline(temp_min,'--','HandleVisibility','off')
yline(temp_max,'--','HandleVisibility','off')

text(13023,temp_min-1,['Min. Temp. ' ,num2str(temp_min,'%.2f'),' deg. C.'])
text(13023,temp_max-1,['Max. Temp. ' ,num2str(temp_max,'%.2f'),' deg. C.'])

hold off

fprintf('Max Temperature: %f\nMin Temperature: %f\n', temp_max, temp_min);


%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%
%figure for temperature control effectiveness
% example taken from time 600 to 2500
idx_start = find(time == 600);
idx_end = find(time == 2500);

%for this run
setpoint = 48;
tracking_tran = 40*0.85;
threshold = 0.3;

%marker points
marker{1} = [1210 1606 1810 1990];
marker{2} = [(40*0.85)-0.8 (setpoint-5) 45.7 setpoint-0.3];

figure('name','Temperature Control Example')
[ax3,h5,h6] = plotyy(time(idx_start:idx_end),avg_temp(idx_start:idx_end),time(idx_start:idx_end),avg_flow(idx_start:idx_end));

hold on

plot(time(idx_start:idx_end),avg_temp_in(idx_start:idx_end),'linewidth', 2, 'g');

set(h5, 'linewidth',2);
set(h6, 'linewidth',2);
set(ax3, 'xtick', time(idx_start):200:time(idx_end));
set(ax3(1), 'ytick', ylim()(1)-10:5:ylim()(2));
set(ax3(2), 'ytick', ylim()(1):5:ylim()(2)+10);

plot([1210,1210], [0,60], '--k','HandleVisibility','off');
plot([1990,1990], [0,60], '--k','HandleVisibility','off');

%time to meet requirement
plot([1606,1606], [0,60], '--k','HandleVisibility','off');

%how close after 10min
plot([1810,1810], [0,60], '--k','HandleVisibility','off');

%markers
plot(marker{1},marker{2}, 'ko', 'markersize', 15)

text(marker{1}(1)+20,marker{2}(1)-1, 'End of Init.', 'FontSize', 15,'HandleVisibility','off');
text(marker{1}(2)+20,marker{2}(2)-1, 'Setpoint - 5', 'FontSize', 15,'HandleVisibility','off');
text(marker{1}(3)+20,marker{2}(3)-1, '!0 min.', 'FontSize', 15,'HandleVisibility','off');
text(marker{1}(4)+20,marker{2}(4)-1, 'Setpoint', 'FontSize', 15,'HandleVisibility','off');

legend('Tracking Temperature', 'Temperature In', 'Points of Interest', 'Flow Counts');

% titles/labels
title('Temperature Control: Time (sec) vs. Temperature (deg. c) and Flow counts')
xlabel('Time (sec)')
ylabel(ax3(1), 'Temperaturea (deg. C)')
ylabel(ax3(2), 'Flow Counts')

hold off

%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%
%data for temperature probe effectiveness

idx_temp = find(time == 801)

temp_mean = mean(temp(1:idx_temp));
temp_in_mean = mean(temp_in(1:idx_temp));

temp_std = std(temp(1:idx_temp));
temp_in_std = std(temp_in(1:idx_temp));

fprintf('Temperature Top:\n\tMean\t= %.2f\n\tSTD\t= %.2f\n', temp_mean, temp_std);
fprintf('Temperature In:\n\tMean\t= %.2f\n\tSTD\t= %.2f\n', temp_in_mean, temp_in_std);


%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%%
%save all figures (uncomment when ready to save figures)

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
